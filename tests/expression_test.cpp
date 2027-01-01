#define PLUGIN_NAMESPACE_BEGIN namespace test_plugin {
#define PLUGIN_NAMESPACE_END }
#include "expression/timeline.h"

#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>

#ifdef NDEBUG
#error Keep assertions enabled for the offline blink checks.
#endif

using namespace test_plugin::expression;
using Bytes = std::vector<std::uint8_t>;

namespace
{
    void check_timeline()
    {
        const Timeline timeline(42);
        const auto same = [](const FacePose& a, const FacePose& b) {
            return a.lids.left == b.lids.left && a.lids.right == b.lids.right &&
                a.horizontal == b.horizontal && a.vertical == b.vertical && a.smile == b.smile;
        };
        assert(same(timeline.at(-1), {}));
        assert(same(timeline.at(std::numeric_limits<double>::infinity()), {}));
        assert(!same(timeline.at(4), Timeline(19).at(4)));
        for (int fps : { 30, 60, 120, 144 })
        {
            FacePose previous{};
            double last = 0;
            double shortest = 10;
            double longest = 0;
            int closures = 0;
            for (int frame = 0; frame <= 120 * fps; ++frame)
            {
                const double t = double(frame) / fps;
                const auto pose = timeline.at(t);
                assert(pose.valid() && pose.lids.left == pose.lids.right);
                assert(pose.weight("LookLeft") * pose.weight("LookRight") == 0);
                assert(pose.weight("LookDown") * pose.weight("LookUp") == 0);
                assert(std::abs(pose.horizontal - previous.horizontal) * fps < 4);
                assert(std::abs(pose.vertical - previous.vertical) * fps < 2.3f);
                assert(std::abs(pose.smile - previous.smile) * fps < 0.25f);
                assert(std::abs(pose.lids.left - previous.lids.left) * fps < 22);
                if (pose.lids.left >= 0.96f && previous.lids.left < 0.96f)
                {
                    if (closures)
                    {
                        shortest = std::min(shortest, t - last);
                        longest = std::max(longest, t - last);
                    }
                    ++closures;
                    last = t;
                }
                if (frame % (fps / 6) == 0)
                    assert(same(pose, Timeline(42).at(double(frame / (fps / 6)) / 6)));
                previous = pose;
            }
            assert(closures == 30 && longest - shortest > 1.0);
        }
        // Rebinding halfway through a gaze shift or blink must preserve its phase.
        const auto before = timeline.at(3.14159);
        for (int i = 0; i < 100; ++i) assert(same(before, timeline.at(3.14159)));
        assert(same(before, Timeline(42).at(3.14159)));
    }

    Bytes fixture()
    {
        Bytes data(64 + 12 * 3 + 12 + 8 * 3);
        std::memcpy(data.data(), "FRTRI003", 8);
        const std::uint32_t fields[]{ 3, 1, 0, 0, 0, 0, 1, 2 };
        std::memcpy(data.data() + 8, fields, sizeof(fields));
        const auto append = [&](auto value) {
            const auto pos = data.size();
            data.resize(pos + sizeof(value));
            std::memcpy(data.data() + pos, &value, sizeof(value));
        };
        for (std::string_view name : { "BlinkLeft", "BlinkRight" })
        {
            append(static_cast<std::uint32_t>(name.size() + 1));
            data.insert(data.end(), name.begin(), name.end());
            data.push_back(0);
            append(0.25f);
            for (int i = 0; i < 9; ++i)
                append(static_cast<std::int16_t>(i == (name == "BlinkLeft" ? 2 : 5) ? -4 : 0));
        }
        return data;
    }

    void check(const Bytes& data, std::ostream* output)
    {
        const auto blink = read_blink(data);
        assert(blink);
        std::vector<Point> base(blink->left.size());
        std::memcpy(base.data(), data.data() + 64, base.size() * sizeof(Point));
        const auto left = blink->sample(base, {}, { 1, 0 }).value();
        const auto right = blink->sample(base, {}, { 0, 1 }).value();
        assert(left != base && right != base && left != right);
        const Weights captured{ 0.5f, 0.25f };
        const auto partial = blink->sample(base, {}, captured).value();
        assert(blink->sample(partial, captured, captured) == partial);
        assert(!blink->sample({}, {}, {}));
        assert(!blink->sample(base, {}, { -1, 0 }));
        assert(!blink->sample(base, { 0, std::numeric_limits<float>::quiet_NaN() }, {}));
        const auto closed = blink->sample(base, {}, { 1, 1 }).value();
        const auto from_partial = blink->sample(partial, captured, { 1, 1 }).value();
        float error = 0;
        for (std::size_t i = 0; i < base.size(); ++i)
            for (std::size_t a = 0; a < 3; ++a)
                error = std::max(error, std::abs(closed[i][a] - from_partial[i][a]));
        assert(error < 0.00002f);
        for (int fps : { 30, 60, 120, 144 })
        {
            float peak = 0;
            for (int frame = 0; frame <= fps / 4; ++frame)
            {
                const float w = blink_weight(double(frame) / fps);
                assert(w >= 0 && w <= 1);
                const auto pose = blink->sample(base, {}, { w, w });
                assert(pose);
                if (w == 0) assert(*pose == base);
                if (w == 1) assert(*pose == closed);
                peak = std::max(peak, w);
            }
            assert(peak > 0.99f);
        }
        if (output)
        {
            for (double t : { 0.0, 0.035, 0.080, 0.145, 0.200 })
            {
                const float w = blink_weight(t);
                const auto pose = blink->sample(base, {}, { w, w }).value();
                output->write(reinterpret_cast<const char*>(pose.data()), pose.size() * sizeof(Point));
            }
            assert(*output);
        }
        std::cout << "vertices=" << base.size() << " partial-capture max error=" << error << '\n';
    }
}

// Offline comparison only. The caller checks the NIF topology before supplying XYZ.
int sample_part(int argc, char** argv)
{
    std::ifstream tri(argv[2], std::ios::binary);
    std::ifstream mesh(argv[3], std::ios::binary);
    if (!tri || !mesh || std::filesystem::exists(argv[4])) return 2;
    const Bytes data(std::istreambuf_iterator<char>(tri), {});
    std::vector<std::string_view> names;
    for (int i = 5; i < argc; ++i) names.emplace_back(argv[i]);
    auto blink = read_blink(data, names);
    if (!blink) return 3;
    std::vector<Point> capture(blink->left.size());
    const auto size = static_cast<std::streamsize>(capture.size() * sizeof(Point));
    if (!mesh.read(reinterpret_cast<char*>(capture.data()), size) || mesh.peek() != EOF) return 4;
    std::ofstream out(argv[4], std::ios::binary);
    if (std::string_view(argv[1]) == "--timeline")
    {
        const Timeline timeline(42);
        for (int i = 0; i <= 600; ++i)
        {
            const auto face = timeline.at(i / 60.0);
            const auto pose = sample_face(*blink, capture, {}, face);
            if (!pose) return 5;
            const float weights[]{ face.lids.left, face.lids.right, face.horizontal, face.vertical, face.smile };
            out.write(reinterpret_cast<const char*>(weights), sizeof(weights));
            out.write(reinterpret_cast<const char*>(pose->data()), size);
        }
    }
    else for (int i = 0; i <= 20; ++i)
    {
        const float w = blink_weight(i / 100.0);
        for (auto& channel : blink->channels) channel.change = 0.5f;
        const auto pose = blink->sample(capture, {}, { w, w });
        if (!pose) return 5;
        out.write(reinterpret_cast<const char*>(pose->data()), size);
    }
    out.close();
    return out ? 0 : 6;
}

int main(int argc, char** argv)
{
    if (argc >= 5 && (std::string_view(argv[1]) == "--part" || std::string_view(argv[1]) == "--timeline"))
        return sample_part(argc, argv);
    check_timeline();
    auto data = fixture();
    check(data, nullptr);
    const auto parsed = read_blink(data).value();
    constexpr std::array<std::string_view, 1> missing{ "MoodHappy" };
    assert(!read_blink(data, missing));
    auto combined = parsed;
    combined.channels.push_back({ "MoodHappy", 0.5f, parsed.left });
    const std::vector<Point> neutral(3);
    assert(combined.sample(neutral, {}, { 1, 0 }).value()[0][2] == -1.5f);
    combined.channels[0].change = -0.5f;
    assert(combined.sample(neutral, {}, {}).value()[0][2] == 0.5f);
    const FacePose captured{ { .5f, .25f }, .1f, -.12f, .3f };
    const auto from_capture = sample_face(combined, neutral, {}, captured).value();
    assert(sample_face(combined, from_capture, captured, captured) == from_capture);
    const auto target = Timeline(42).at(4);
    const auto rebound = sample_face(combined, from_capture, captured, target).value();
    const auto direct = sample_face(combined, neutral, {}, target).value();
    assert(std::abs(rebound[0][2] - direct[0][2]) < 1e-6f);
    combined.channels[0].change = 2;
    assert(!combined.sample(neutral, {}, {}));
    assert(parsed.left[0][2] == -1 && parsed.right[1][2] == -1 && parsed.left[1][2] == 0);
    for (std::size_t n = 0; n < data.size(); ++n)
        assert(!read_blink(std::span(data).first(n)));
    data[8] = 4;
    assert(!read_blink(data));
    data = fixture();
    // First label after the header, positions, triangle and UVs.
    data[64 + 36 + 12 + 24 + 4] = 'X';
    assert(!read_blink(data));
    data = fixture();
    data.pop_back();
    assert(!read_blink(data));
    assert(!parsed.sample(std::vector<Point>(2), {}, {}));
    assert(!parsed.sample(std::vector<Point>(3), {}, { 0, 1.01f }));
    assert(blink_weight(0.035) == 0.5f && blink_weight(0.145) == 0.5f);
    assert(blink_weight(0.08) == 1 && blink_weight(0.20) == 0);
    if (argc == 3)
    {
        std::ifstream input(argv[1], std::ios::binary);
        if (!input || std::filesystem::exists(argv[2])) return 2;
        const Bytes real(std::istreambuf_iterator<char>(input), {});
        if (!read_blink(real)) return 3;
        std::ofstream output(argv[2], std::ios::binary);
        if (!output) return 4;
        check(real, &output);
        output.close();
        if (!output) return 4;
    }
    else if (argc != 1) return 2;
    std::cout << "Offline blink checks passed\n";
}
