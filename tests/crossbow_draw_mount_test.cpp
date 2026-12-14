//
// Created by AmazingBuff on 2026/12/14.
//
// Offline math check. Include src and extern/CommonLibSSE/include, link CommonLibSSE.lib (/MD).
#define PLUGIN_NAMESPACE_BEGIN namespace test_plugin {
#define PLUGIN_NAMESPACE_END }
#include "animation/pose.h"

#include <cassert>
#include <cmath>
#include <cstdio>

#ifdef NDEBUG
#error This test requires assertions.
#endif

namespace
{
    void check_same_pose(RE::NiTransform const& actual, RE::NiTransform const& expected)
    {
        assert((actual.translate - expected.translate).Length() < 0.0001f);
        assert(std::abs(actual.scale - expected.scale) < 0.0001f);
        for (int row = 0; row < 3; ++row)
            for (int col = 0; col < 3; ++col)
                assert(std::abs(actual.rotate.entry[row][col] - expected.rotate.entry[row][col]) < 0.0001f);
    }
}

int main()
{
    using test_plugin::blend_draw_mount;
    RE::NiTransform right;
    right.translate = { 6.0f, -487.0f, 35.0f };
    right.rotate.MakeZRotation(1.3f);
    right.scale = 0.32f;
    RE::NiTransform left;
    left.translate = { -2.0f, -481.0f, 29.0f };
    left.rotate.MakeXRotation(-0.7f);
    left.scale = 0.31f;
    RE::NiTransform model;
    model.translate = { -2.2f, 0.5f, 3.0f };
    model.rotate.MakeYRotation(0.45f);
    model.scale = 1.05f;

    check_same_pose(right * blend_draw_mount(right, left, model, 1.0f), right * model);
    check_same_pose(right * blend_draw_mount(right, left, model, 0.0f), left * model);
    for (int frame = 0; frame < 5; ++frame)
    {
        right.translate.z -= 2.0f;
        left.translate.x += 0.5f;
        RE::NiTransform const middle = right * blend_draw_mount(right, left, {}, 0.5f);
        assert((middle.translate - (left.translate + right.translate) * 0.5f).Length() < 0.0001f);
        check_same_pose(right * blend_draw_mount(right, left, model, 0.5f), middle * model);
    }
    right.scale = 0.0f;
    check_same_pose(blend_draw_mount(right, left, model, 0.5f), model);
    std::puts("crossbow mount transforms passed");
}
