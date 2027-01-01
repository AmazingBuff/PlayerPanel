#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <optional>
#include <random>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

PLUGIN_NAMESPACE_BEGIN
namespace oar
{
    enum class DataScope : std::uint8_t
    {
        e_local = 1,
        e_submod = 2,
        e_replacer_mod = 4,
        e_reference = 8
    };

    struct StateKey
    {
        DataScope scope = DataScope::e_local;
        std::uint64_t owner = 0;
        std::uint64_t group = 0;

        bool operator==(StateKey const&) const = default;
    };

    struct StateKeyHash
    {
        std::size_t operator()(StateKey const& key) const noexcept
        {
            std::size_t seed = std::hash<std::uint64_t>{}(key.owner);
            seed ^= std::hash<std::uint64_t>{}(key.group) + 0x9e3779b9 + (seed << 6) + (seed >> 2);
            seed ^= static_cast<std::size_t>(key.scope) + 0x9e3779b9 + (seed << 6) + (seed >> 2);
            return seed;
        }
    };

    struct VariantEntry
    {
        std::uint16_t index = 0xFFFF;
        bool once = false;
        std::string path;
    };

    struct VariantOptions
    {
        StateKey key;
        bool sequential = false;
        bool blend_between = false;
        bool reset_on_loop = true;
        bool share_history = false;
        std::vector<VariantEntry> sequence;
        std::vector<std::uint16_t> random;
        std::vector<std::string> random_paths;
        std::vector<float> cumulative;
    };

    struct VariantPick
    {
        std::uint16_t index = 0xFFFF;
        std::size_t position = std::numeric_limits<std::size_t>::max();
    };

    class SelectionState
    {
    public:
        explicit SelectionState(std::uint32_t seed = 0x50414E4C) : m_random(seed) {}

        void reset()
        {
            m_conditions.clear();
            m_variants.clear();
        }

        [[nodiscard]] std::optional<float> random(StateKey key, std::uint64_t condition,
            std::uint64_t clip, bool reset_on_loop, float minimum, float maximum)
        {
            if (!std::isfinite(minimum) || !std::isfinite(maximum) || minimum > maximum)
                return std::nullopt;
            const RandomKey lookup{ key, condition };
            auto [entry, added] = m_conditions.try_emplace(lookup);
            if (added)
            {
                entry->second.value = static_cast<float>(static_cast<double>(minimum) +
                    (static_cast<double>(maximum) - minimum) * unit_random());
                entry->second.reset_on_loop = reset_on_loop;
            }
            register_clip(entry->second.clips, clip);
            return entry->second.value;
        }

        [[nodiscard]] std::optional<VariantPick> variant(VariantOptions const& options, std::uint64_t clip)
        {
            auto [entry, added] = m_variants.try_emplace(options.key);
            VariantState& state = entry->second;
            if (added) state.reset_on_loop = options.reset_on_loop;
            History const& history = state.histories[clip];
            if (!options.sequence.empty())
            {
                const std::size_t start = history.next % options.sequence.size();
                for (std::size_t offset = 0; offset < options.sequence.size(); ++offset)
                {
                    const std::size_t position = (start + offset) % options.sequence.size();
                    if (!options.sequence[position].once || !played(state, history, options, position))
                        return VariantPick{ options.sequence[position].index, position };
                }
            }
            if (options.sequential || options.random.empty() || options.random.size() != options.cumulative.size())
                return std::nullopt;
            float previous = 0.0f;
            for (float weight : options.cumulative)
            {
                if (!std::isfinite(weight) || weight < previous || weight > 1.00001f)
                    return std::nullopt;
                previous = weight;
            }
            if (previous < 0.99999f) return std::nullopt;
            if (!state.random) state.random = unit_random();
            const auto found = std::upper_bound(options.cumulative.begin(), options.cumulative.end(), *state.random);
            const std::size_t index = found == options.cumulative.end() ? options.random.size() - 1 :
                static_cast<std::size_t>(found - options.cumulative.begin());
            return VariantPick{ options.random[index] };
        }

        void commit(VariantOptions const& options, VariantPick const& pick, std::uint64_t clip)
        {
            deactivate(clip, &options.key);
            VariantState& state = m_variants[options.key];
            register_clip(state.active, clip);
            if (pick.position >= options.sequence.size()) return;
            History& history = state.histories[clip];
            if (options.sequence[pick.position].once)
            {
                std::vector<bool>& flags = options.share_history ? state.shared_played : history.played;
                flags.resize(std::max(flags.size(), options.sequence.size()), false);
                flags[pick.position] = true;
            }
            history.next = (pick.position + 1) % options.sequence.size();
            for (std::size_t offset = 0; offset < options.sequence.size(); ++offset)
            {
                const std::size_t position = (history.next + offset) % options.sequence.size();
                if (!options.sequence[position].once || !played(state, history, options, position))
                {
                    history.next = position;
                    return;
                }
            }
            if (options.sequential)
            {
                for (std::size_t offset = 0; offset < options.sequence.size(); ++offset)
                {
                    const std::size_t position =
                        (history.next + options.sequence.size() - 1 - offset) % options.sequence.size();
                    if (!options.sequence[position].once)
                    {
                        history.next = position;
                        return;
                    }
                }
                history.played.clear();
                history.next = 0;
            }
        }

        void loop(std::uint64_t clip)
        {
            std::erase_if(m_conditions, [&](auto const& entry)
            {
                return entry.second.reset_on_loop &&
                    std::ranges::find(entry.second.clips, clip) != entry.second.clips.end();
            });
            for (auto& [key, state] : m_variants)
            {
                const auto active = std::ranges::find(state.active, clip);
                if (state.reset_on_loop && active != state.active.end() &&
                    (key.scope == DataScope::e_local || active == state.active.begin()))
                    state.random.reset();
            }
        }

        void deactivate(std::uint64_t clip, StateKey const* keep = nullptr)
        {
            for (auto& [key, state] : m_variants)
            {
                if (keep && key == *keep) continue;
                if (std::erase(state.active, clip) == 0) continue;
                const auto history = state.histories.find(clip);
                if (history != state.histories.end()) history->second.next = 0;
            }
        }

        void activate(std::uint64_t clip)
        {
            deactivate(clip);
            std::erase_if(m_conditions, [&](auto const& entry)
            {
                return entry.first.key.scope == DataScope::e_local && entry.first.key.owner == clip;
            });
            std::erase_if(m_variants, [&](auto const& entry)
            {
                return entry.first.scope == DataScope::e_local && entry.first.owner == clip;
            });
            for (auto& [key, state] : m_variants)
            {
                (void)key;
                state.histories.erase(clip);
            }
        }

    private:
        struct RandomKey
        {
            StateKey key;
            std::uint64_t condition = 0;
            bool operator==(RandomKey const&) const = default;
        };

        struct RandomKeyHash
        {
            std::size_t operator()(RandomKey const& key) const noexcept
            {
                return StateKeyHash{}(key.key) ^
                    (std::hash<std::uint64_t>{}(key.condition) + 0x9e3779b9);
            }
        };

        struct RandomState
        {
            float value = 0.0f;
            bool reset_on_loop = false;
            std::vector<std::uint64_t> clips;
        };

        struct History
        {
            std::size_t next = 0;
            std::vector<bool> played;
        };

        struct VariantState
        {
            bool reset_on_loop = true;
            std::optional<double> random;
            std::unordered_map<std::uint64_t, History> histories;
            std::vector<bool> shared_played;
            std::vector<std::uint64_t> active;
        };

        static void register_clip(std::vector<std::uint64_t>& clips, std::uint64_t clip)
        {
            if (std::ranges::find(clips, clip) == clips.end()) clips.push_back(clip);
        }

        static bool played(VariantState const& state, History const& history,
            VariantOptions const& options, std::size_t position)
        {
            std::vector<bool> const& flags = options.share_history ? state.shared_played : history.played;
            return position < flags.size() && flags[position];
        }

        double unit_random() { return static_cast<double>(m_random() >> 8) / 16777216.0; }

        std::mt19937 m_random;
        std::unordered_map<RandomKey, RandomState, RandomKeyHash> m_conditions;
        std::unordered_map<StateKey, VariantState, StateKeyHash> m_variants;
    };
}
PLUGIN_NAMESPACE_END
