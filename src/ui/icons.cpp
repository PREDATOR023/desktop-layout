#include "ui/icons.hpp"

#include <algorithm>
#include <cmath>

namespace ritmada {

namespace {

constexpr float kPi = 3.14159265358979323846f;

} // namespace

void draw_icon(ImDrawList* dl, Icon icon, ImVec2 center, float size, ImU32 col) {
    if (dl == nullptr || size <= 0.0f) {
        return;
    }

    const float r = size * 0.5f;
    const float t = std::max(1.2f, size * 0.085f);
    const float cx = center.x;
    const float cy = center.y;

    switch (icon) {
    case Icon::Logo: {
        // Stylized Neverlose geometric diamond + N-slash
        const ImVec2 pts[4] = {
            {cx, cy - r * 0.95f},
            {cx + r * 0.85f, cy},
            {cx, cy + r * 0.95f},
            {cx - r * 0.85f, cy}
        };
        dl->AddQuad(pts[0], pts[1], pts[2], pts[3], col, t * 1.15f);
        dl->AddLine(ImVec2(cx - r * 0.34f, cy + r * 0.34f), ImVec2(cx - r * 0.34f, cy - r * 0.34f), col, t);
        dl->AddLine(ImVec2(cx - r * 0.34f, cy - r * 0.34f), ImVec2(cx + r * 0.34f, cy + r * 0.34f), col, t);
        dl->AddLine(ImVec2(cx + r * 0.34f, cy + r * 0.34f), ImVec2(cx + r * 0.34f, cy - r * 0.34f), col, t);
        break;
    }
    case Icon::Rage: {
        // Tactical crosshair + target ring
        dl->AddCircle(center, r * 0.68f, col, 20, t);
        dl->AddCircleFilled(center, r * 0.16f, col, 12);
        dl->AddLine(ImVec2(cx - r * 0.95f, cy), ImVec2(cx - r * 0.38f, cy), col, t);
        dl->AddLine(ImVec2(cx + r * 0.38f, cy), ImVec2(cx + r * 0.95f, cy), col, t);
        dl->AddLine(ImVec2(cx, cy - r * 0.95f), ImVec2(cx, cy - r * 0.38f), col, t);
        dl->AddLine(ImVec2(cx, cy + r * 0.38f), ImVec2(cx, cy + r * 0.95f), col, t);
        break;
    }
    case Icon::Legit: {
        // Precision reticle with corner brackets
        const float b = r * 0.72f;
        const float c = r * 0.32f;
        dl->AddLine(ImVec2(cx - b, cy - b + c), ImVec2(cx - b, cy - b), col, t);
        dl->AddLine(ImVec2(cx - b, cy - b), ImVec2(cx - b + c, cy - b), col, t);
        dl->AddLine(ImVec2(cx + b - c, cy - b), ImVec2(cx + b, cy - b), col, t);
        dl->AddLine(ImVec2(cx + b, cy - b), ImVec2(cx + b, cy - b + c), col, t);
        dl->AddLine(ImVec2(cx - b, cy + b - c), ImVec2(cx - b, cy + b), col, t);
        dl->AddLine(ImVec2(cx - b, cy + b), ImVec2(cx - b + c, cy + b), col, t);
        dl->AddLine(ImVec2(cx + b - c, cy + b), ImVec2(cx + b, cy + b), col, t);
        dl->AddLine(ImVec2(cx + b, cy + b), ImVec2(cx + b, cy + b - c), col, t);
        dl->AddCircle(center, r * 0.24f, col, 14, t);
        break;
    }
    case Icon::Players: {
        // Eye icon
        const ImVec2 left(cx - r * 0.92f, cy);
        const ImVec2 right(cx + r * 0.92f, cy);
        dl->AddBezierCubic(left, ImVec2(cx - r * 0.4f, cy - r * 0.75f), ImVec2(cx + r * 0.4f, cy - r * 0.75f), right, col, t);
        dl->AddBezierCubic(right, ImVec2(cx + r * 0.4f, cy + r * 0.75f), ImVec2(cx - r * 0.4f, cy + r * 0.75f), left, col, t);
        dl->AddCircle(center, r * 0.34f, col, 16, t);
        dl->AddCircleFilled(center, r * 0.14f, col, 10);
        break;
    }
    case Icon::World: {
        // Globe
        dl->AddCircle(center, r * 0.80f, col, 22, t);
        dl->AddLine(ImVec2(cx - r * 0.78f, cy), ImVec2(cx + r * 0.78f, cy), col, t * 0.9f);
        dl->AddLine(ImVec2(cx, cy - r * 0.78f), ImVec2(cx, cy + r * 0.78f), col, t * 0.9f);
        dl->AddBezierCubic(
            ImVec2(cx, cy - r * 0.80f),
            ImVec2(cx - r * 0.46f, cy - r * 0.3f),
            ImVec2(cx - r * 0.46f, cy + r * 0.3f),
            ImVec2(cx, cy + r * 0.80f),
            col, t * 0.85f
        );
        dl->AddBezierCubic(
            ImVec2(cx, cy - r * 0.80f),
            ImVec2(cx + r * 0.46f, cy - r * 0.3f),
            ImVec2(cx + r * 0.46f, cy + r * 0.3f),
            ImVec2(cx, cy + r * 0.80f),
            col, t * 0.85f
        );
        break;
    }
    case Icon::Radar: {
        // Radar sweep
        dl->AddCircle(center, r * 0.82f, col, 22, t);
        dl->AddCircle(center, r * 0.44f, col, 16, t * 0.85f);
        dl->AddLine(center, ImVec2(cx + r * 0.58f, cy - r * 0.58f), col, t);
        dl->AddCircleFilled(ImVec2(cx + r * 0.34f, cy - r * 0.18f), r * 0.13f, col, 10);
        break;
    }
    case Icon::Skins: {
        // Stylized weapon/knife blade + handle
        const ImVec2 blade[4] = {
            {cx - r * 0.15f, cy + r * 0.15f},
            {cx + r * 0.80f, cy - r * 0.80f},
            {cx + r * 0.65f, cy - r * 0.25f},
            {cx + r * 0.05f, cy + r * 0.35f}
        };
        dl->AddQuad(blade[0], blade[1], blade[2], blade[3], col, t);
        dl->AddLine(ImVec2(cx - r * 0.25f, cy + r * 0.05f), ImVec2(cx + r * 0.15f, cy + r * 0.45f), col, t * 1.1f);
        dl->AddLine(ImVec2(cx - r * 0.10f, cy + r * 0.25f), ImVec2(cx - r * 0.68f, cy + r * 0.82f), col, t * 1.35f);
        break;
    }
    case Icon::Misc: {
        // Three horizontal sliders
        for (int i = -1; i <= 1; ++i) {
            const float y = cy + static_cast<float>(i) * r * 0.54f;
            dl->AddLine(ImVec2(cx - r * 0.80f, y), ImVec2(cx + r * 0.80f, y), col, t);
            const float kx = cx + (i == 0 ? r * 0.30f : (i < 0 ? -r * 0.28f : -r * 0.05f));
            dl->AddCircleFilled(ImVec2(kx, y), r * 0.17f, col, 10);
        }
        break;
    }
    case Icon::Offsets: {
        // Terminal window (>_)
        dl->AddRect(ImVec2(cx - r * 0.85f, cy - r * 0.68f), ImVec2(cx + r * 0.85f, cy + r * 0.68f), col, r * 0.2f, 0, t);
        dl->AddLine(ImVec2(cx - r * 0.45f, cy - r * 0.25f), ImVec2(cx - r * 0.15f, cy), col, t);
        dl->AddLine(ImVec2(cx - r * 0.15f, cy), ImVec2(cx - r * 0.45f, cy + r * 0.25f), col, t);
        dl->AddLine(ImVec2(cx + r * 0.05f, cy + r * 0.25f), ImVec2(cx + r * 0.48f, cy + r * 0.25f), col, t);
        break;
    }
    case Icon::Configs: {
        // Folder
        const ImVec2 pts[6] = {
            {cx - r * 0.82f, cy - r * 0.62f},
            {cx - r * 0.22f, cy - r * 0.62f},
            {cx - r * 0.05f, cy - r * 0.38f},
            {cx + r * 0.82f, cy - r * 0.38f},
            {cx + r * 0.82f, cy + r * 0.66f},
            {cx - r * 0.82f, cy + r * 0.66f}
        };
        dl->AddPolyline(pts, 6, col, ImDrawFlags_Closed, t);
        break;
    }
    case Icon::Search: {
        // Magnifier
        const ImVec2 lens(cx - r * 0.16f, cy - r * 0.16f);
        dl->AddCircle(lens, r * 0.52f, col, 18, t);
        dl->AddLine(ImVec2(cx + r * 0.22f, cy + r * 0.22f), ImVec2(cx + r * 0.78f, cy + r * 0.78f), col, t * 1.25f);
        break;
    }
    case Icon::Save: {
        // Floppy disk
        const ImVec2 pts[5] = {
            {cx - r * 0.76f, cy - r * 0.76f},
            {cx + r * 0.45f, cy - r * 0.76f},
            {cx + r * 0.76f, cy - r * 0.45f},
            {cx + r * 0.76f, cy + r * 0.76f},
            {cx - r * 0.76f, cy + r * 0.76f}
        };
        dl->AddPolyline(pts, 5, col, ImDrawFlags_Closed, t);
        dl->AddRect(ImVec2(cx - r * 0.42f, cy - r * 0.76f), ImVec2(cx + r * 0.22f, cy - r * 0.26f), col, 0.0f, 0, t * 0.9f);
        dl->AddRect(ImVec2(cx - r * 0.45f, cy + r * 0.14f), ImVec2(cx + r * 0.45f, cy + r * 0.76f), col, 0.0f, 0, t * 0.9f);
        break;
    }
    case Icon::Gear: {
        // Gear with 6 teeth
        dl->AddCircle(center, r * 0.44f, col, 16, t);
        dl->AddCircle(center, r * 0.18f, col, 12, t * 0.9f);
        for (int i = 0; i < 6; ++i) {
            const float ang = static_cast<float>(i) * (kPi / 3.0f);
            dl->AddLine(
                ImVec2(cx + std::cos(ang) * r * 0.50f, cy + std::sin(ang) * r * 0.50f),
                ImVec2(cx + std::cos(ang) * r * 0.84f, cy + std::sin(ang) * r * 0.84f),
                col, t * 1.35f
            );
        }
        break;
    }
    case Icon::Shield: {
        // Shield
        const ImVec2 pts[5] = {
            {cx, cy - r * 0.86f},
            {cx + r * 0.74f, cy - r * 0.55f},
            {cx + r * 0.62f, cy + r * 0.25f},
            {cx, cy + r * 0.88f},
            {cx - r * 0.62f, cy + r * 0.25f}
        };
        const ImVec2 full[6] = {
            pts[0], pts[1], pts[2], pts[3], pts[4], {cx - r * 0.74f, cy - r * 0.55f}
        };
        dl->AddPolyline(full, 6, col, ImDrawFlags_Closed, t);
        dl->AddLine(ImVec2(cx - r * 0.22f, cy + r * 0.02f), ImVec2(cx - r * 0.04f, cy + r * 0.24f), col, t);
        dl->AddLine(ImVec2(cx - r * 0.04f, cy + r * 0.24f), ImVec2(cx + r * 0.28f, cy - r * 0.18f), col, t);
        break;
    }
    case Icon::Check: {
        dl->AddLine(ImVec2(cx - r * 0.65f, cy + r * 0.05f), ImVec2(cx - r * 0.15f, cy + r * 0.52f), col, t * 1.25f);
        dl->AddLine(ImVec2(cx - r * 0.15f, cy + r * 0.52f), ImVec2(cx + r * 0.68f, cy - r * 0.45f), col, t * 1.25f);
        break;
    }
    case Icon::Warning: {
        const ImVec2 top(cx, cy - r * 0.80f);
        const ImVec2 br(cx + r * 0.84f, cy + r * 0.72f);
        const ImVec2 bl(cx - r * 0.84f, cy + r * 0.72f);
        dl->AddTriangle(top, br, bl, col, t);
        dl->AddLine(ImVec2(cx, cy - r * 0.28f), ImVec2(cx, cy + r * 0.22f), col, t);
        dl->AddCircleFilled(ImVec2(cx, cy + r * 0.46f), r * 0.10f, col, 8);
        break;
    }
    case Icon::Trash: {
        dl->AddLine(ImVec2(cx - r * 0.70f, cy - r * 0.45f), ImVec2(cx + r * 0.70f, cy - r * 0.45f), col, t);
        dl->AddRect(ImVec2(cx - r * 0.26f, cy - r * 0.75f), ImVec2(cx + r * 0.26f, cy - r * 0.45f), col, 0.0f, 0, t);
        dl->AddRect(ImVec2(cx - r * 0.52f, cy - r * 0.45f), ImVec2(cx + r * 0.52f, cy + r * 0.76f), col, 0.0f, 0, t);
        dl->AddLine(ImVec2(cx - r * 0.18f, cy - r * 0.20f), ImVec2(cx - r * 0.18f, cy + r * 0.52f), col, t * 0.85f);
        dl->AddLine(ImVec2(cx + r * 0.18f, cy - r * 0.20f), ImVec2(cx + r * 0.18f, cy + r * 0.52f), col, t * 0.85f);
        break;
    }
    }
}

} // namespace ritmada
