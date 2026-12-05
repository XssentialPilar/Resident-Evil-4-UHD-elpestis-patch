#include "aspect-model.h"

extern "C" void re4as(int width, int height, AspectState& state, const AspectReference& reference) {
    if (width <= 0 || height <= 0 ||
        (state.width == unsigned(width) && state.height == unsigned(height))) return;

    const double aspect = static_cast<double>(width) / height;
    const double canvasWidth = aspect * reference.fullHeight;
    const double relative = canvasWidth / reference.fullWidth;
    const double camera = aspect * reference.cameraCalibration;

    state.aspect = static_cast<float>(aspect);
    state.worldWidth = canvasWidth;
    state.uiWidth = canvasWidth < reference.fullWidth ? reference.fullWidth : canvasWidth;
    state.fitX = relative > reference.unit ? static_cast<float>(relative) : reference.unit;
    state.fitY = relative < reference.unit ? static_cast<float>(reference.unit / relative) : reference.unit;
    const float halfWidth = static_cast<float>(reference.fullWidth) * reference.half * reference.half;
    const float halfHeight = static_cast<float>(reference.fullHeight) * reference.half * reference.half;
    state.hudRight = halfWidth * (state.fitX - reference.unit);
    state.hudBottom = halfHeight * (state.fitY - reference.unit);
    // Preserve the original horizontal field on tall displays. The viewport
    // already opens the horizontal field on displays wider than 16:9.
    state.focalScale = relative < reference.unit ? static_cast<float>(relative) : reference.unit;
    state.camera = static_cast<float>(camera);
    state.effect = reference.effectNumerator / camera;
    state.width = static_cast<unsigned>(width);
    state.height = static_cast<unsigned>(height);
    ++state.changes;
}

extern "C" void re4fit(float* bounds, const AspectState& state, const AspectReference& reference) {
    if (!state.width) return;

    float scale = state.fitY;
    if (state.fitX > reference.unit) {
        bounds += 2;
        scale = state.fitX;
    }
    if (scale <= reference.unit) return;

    const float center = (bounds[0] + bounds[1]) * reference.half;
    const float halfSpan = (bounds[0] - bounds[1]) * reference.half * scale;
    bounds[0] = center + halfSpan;
    bounds[1] = center - halfSpan;
}

template<bool Horizontal>
[[gnu::always_inline]] static inline void draw_reflected_edges(UiSprite& edge, float low, float high, float uvLow, float uvHigh,
                                 float visibleLow, float visibleHigh, AspectState& state, DrawUiSprite draw) {
    const float span = high - low;
    const auto paint = [&](float first, float last, float uvFirst, float uvLast) {
        if constexpr (Horizontal) {
            edge.corners[0].x = edge.corners[3].x = first;
            edge.corners[1].x = edge.corners[2].x = last;
            edge.u0 = uvFirst;
            edge.u1 = uvLast;
        } else {
            edge.corners[2].y = edge.corners[3].y = first;
            edge.corners[0].y = edge.corners[1].y = last;
            edge.v1 = uvFirst;
            edge.v0 = uvLast;
        }
        draw(&edge);
        ++state.backdropDraws;
    };

    float inside = uvLow;
    float outside = uvHigh;
    while (low > visibleLow) {
        const float next = low - span > visibleLow ? low - span : visibleLow;
        paint(next, low, inside + (outside - inside) * ((low - next) / span), inside);
        low = next;
        const float previous = inside;
        inside = outside;
        outside = previous;
    }
    inside = uvHigh;
    outside = uvLow;
    while (high < visibleHigh) {
        const float next = high + span < visibleHigh ? high + span : visibleHigh;
        paint(high, next, inside, inside + (outside - inside) * ((next - high) / span));
        high = next;
        const float previous = inside;
        inside = outside;
        outside = previous;
    }
}

extern "C" void re4bg(const UiSprite& sprite, AspectState& state, const AspectReference& reference,
                      DrawUiSprite draw, bool gameplay) {
    constexpr unsigned actionButton = 0x20;
    constexpr unsigned lifeMeter = 0x21;
    constexpr unsigned bulletIcon = 0x32;
    constexpr unsigned laserGauge = 0x34;
    const bool cornerHud = sprite.group == lifeMeter || sprite.group == bulletIcon ||
                           sprite.group == laserGauge;
    if (gameplay && (cornerHud || sprite.group == actionButton) &&
        (state.hudBottom > 0 || (cornerHud && state.hudRight > 0))) {
        UiSprite anchored;
        __builtin_memcpy_inline(&anchored, &sprite, sizeof(anchored));
        if (cornerHud) anchored.transform[3] += state.hudRight;
        anchored.transform[7] -= state.hudBottom;
        draw(&anchored);
        return;
    }

    draw(&sprite);
    if (!state.width || sprite.shape != 0) return;

    const bool options = sprite.group == 0x2b && sprite.mark == 0;
    const bool subscreen = sprite.group <= 0x1f;
    const bool menuArtwork = sprite.group == 0x26 || sprite.group == 0x27 || sprite.group == 0x28 ||
                             sprite.group == 0x29 || sprite.group == 0x99;
    if (!(options || subscreen || menuArtwork)) return;

    const float* transform = sprite.transform;
    if (transform[0] != reference.unit || transform[5] != reference.unit ||
        transform[1] != 0 || transform[4] != 0 ||
        transform[2] != 0 || transform[6] != 0 || transform[11] != 0) return;

    const auto& topLeft = sprite.corners[0];
    const auto& topRight = sprite.corners[1];
    const auto& bottomRight = sprite.corners[2];
    const auto& bottomLeft = sprite.corners[3];
    if (topLeft.x != bottomLeft.x || topRight.x != bottomRight.x ||
        topLeft.y != topRight.y || bottomLeft.y != bottomRight.y ||
        topLeft.z != 0 || topRight.z != 0 || bottomLeft.z != 0 || bottomRight.z != 0) return;

    // The sprite camera maps the safe 16:9 area to a centered 640 x 360 canvas.
    // Reflect the unused margin at the original texture scale.
    const float designX = static_cast<float>(reference.fullWidth) * reference.half * reference.half;
    const float designY = static_cast<float>(reference.fullHeight) * reference.half * reference.half;
    const float origin = reference.unit - reference.unit;
    const float centerX = transform[3];
    const float centerY = transform[7];
    if (!(topLeft.x + centerX <= origin - designX && topRight.x + centerX >= designX &&
          bottomLeft.y + centerY <= origin - designY && topLeft.y + centerY >= designY)) return;

    UiSprite edge;
    __builtin_memcpy_inline(&edge, &sprite, sizeof(edge));
    const float boundX = state.fitX * designX;
    const float boundY = state.fitY * designY;
    if (state.fitX > reference.unit)
        draw_reflected_edges<true>(edge, topLeft.x, topRight.x, sprite.u0, sprite.u1,
                                   origin - boundX - centerX, boundX - centerX, state, draw);
    if (state.fitY > reference.unit)
        draw_reflected_edges<false>(edge, bottomLeft.y, topLeft.y, sprite.v1, sprite.v0,
                                    origin - boundY - centerY, boundY - centerY, state, draw);
}
