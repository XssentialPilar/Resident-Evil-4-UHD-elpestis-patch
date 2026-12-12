#include "acoustics-model.h"

[[gnu::always_inline]] static inline Point3 add(Point3 a, Point3 b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}
[[gnu::always_inline]] static inline Point3 sub(Point3 a, Point3 b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}
[[gnu::always_inline]] static inline Point3 scale(Point3 a, float k) {
    return {a.x * k, a.y * k, a.z * k};
}
[[gnu::always_inline]] static inline float dot(Point3 a, Point3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
[[gnu::always_inline]] static inline float length(Point3 a) {
    return __builtin_sqrtf(dot(a, a));
}
[[gnu::always_inline]] static inline float clamp(float x, float lo, float hi) {
    return x < lo ? lo : x > hi ? hi : x;
}
[[gnu::always_inline]] static inline bool valid(Point3 a) {
    return dot(a, a) < 1.0e12f;
}
[[gnu::always_inline]] static inline bool blocked(const AcousticWorld& w, const Point3& from,
                                                 const Point3& to, unsigned selector) {
    w.state->rays += 1;
    return w.cast(w.mesh, &to, &from, selector, 0x00404000) ||
           w.cast(w.mesh, &from, &to, selector, 0x00404000);
}

extern "C" unsigned re4rge(float distance, unsigned authored, unsigned nominal) {
    if (!(distance >= 0 && distance <= 1.0e6f) || nominal == 0 || nominal > 127) return authored;
    const float blend = clamp((distance - 3500.f) / 4500.f, 0, 1);
    const float range = 5200.f / (5200.f + clamp(distance - 2600.f, 0, 1.0e6f));
    const float air = distance / 46000.f;
    const float pressure = nominal * range / (1 + air * air);
    // The engine reserves its lowest step for live but practically silent
    // cues. Keep useful resolution for quiet sources over dialogue distances.
    const float reach = clamp((54000.f - distance) / 42000.f, 0, 1);
    const float quiet = (nominal < 9 ? nominal : 9) * reach;
    // A zero from either spatial curve makes the game stop the entire cue.
    // Keep a live source in range even across a gap in the near curve.
    const float estimate = blend * pressure;
    const unsigned floor = static_cast<unsigned>((estimate > quiet ? estimate : quiet) + .5f);
    return authored >= floor ? authored : floor;
}

static bool roofAt(const AcousticWorld& w, const AcousticTuning& t, Point3 p) {
    // A small offset avoids a degenerate horizontal projection in SAT.
    return blocked(w, p, add(p, {t.endpointGap, t.roofRange, 0}), 0);
}

// Refine a verified intersection along the same segment. The SAT query
// includes a native spatial index and supports transformed room colliders.
[[gnu::always_inline]] static inline float firstSurface(const AcousticWorld& w, const AcousticTuning& t,
             Point3 from, Point3 direction, float far, unsigned selector) {
    float near = 0;
    for (unsigned i = 0; i < 8; ++i) {
        const float probe = (near + far) * t.half;
        const Point3 point = add(from, scale(direction, probe));
        if (blocked(w, from, point, selector)) far = probe;
        else near = probe;
    }
    return far;
}

struct Aperture {
    Point3 center;
    float area, width;
};

static Aperture measureOpening(const AcousticWorld& w, const AcousticTuning& t, Point3 at,
                               Point3 across, Point3 lateral);

static float voiceTransmission(float area, float first, float second) {
    // A speech-weighted wavelength keeps the wide opening close to the
    // unobstructed level without flattening the response of small openings.
    const float effectiveDistance = first * second * .001f / (first + second + 1.f);
    return __builtin_sqrtf(area / (area + .6597345f * effectiveDistance + .02f));
}

static float sampleEnclosure(const AcousticWorld& w, const AcousticTuning& t, Point3 ears,
                             float height, bool roofed, float fallback, float& openFraction) {
    AcousticState& state = *w.state;
    if (!roofed) {
        state.floorArea = state.roomVolume = state.solidAngle = 0;
        state.ambientDirection = {};
        state.ambientGain = 1.f;
        return fallback;
    }
    constexpr unsigned sectors = 32;
    constexpr float turnCos = .98078528f;
    constexpr float turnSin = .19509032f;
    float spans[sectors]{};
    Point3 direction{1, 0, 0};
    float meanWall = 0;
    unsigned walls = 0;
    for (unsigned i = 0; i < sectors; ++i) {
        if (blocked(w, ears, add(ears, scale(direction, t.roomRange)), 0x80)) {
            spans[i] = firstSurface(w, t, ears, direction, t.roomRange, 0x80);
            meanWall += spans[i];
            ++walls;
        }
        direction = {direction.x * turnCos - direction.z * turnSin, 0,
                     direction.z * turnCos + direction.x * turnSin};
    }
    const float typicalWall = walls ? meanWall / walls : 6000.f;
    float area = 0, perimeter = 0, solidAngle = 0;
    Point3 arrivals{};
    struct Arrival { Aperture aperture; float solidAngle; };
    Arrival openings[16];
    unsigned openingCount = 0;
    for (unsigned i = 0; i < sectors; ++i) {
        const float radius = spans[i] > 0 ? spans[i] : typicalWall;
        const float next = spans[(i + 1) % sectors] > 0 ? spans[(i + 1) % sectors] : typicalWall;
        area += radius * next * turnSin * t.half;
        const float dx = radius - next * turnCos;
        const float dz = next * turnSin;
        perimeter += __builtin_sqrtf(dx * dx + dz * dz);
    }
    // Search at a finer angular resolution than the room-volume estimator.
    // Include the previous bearings so openings found at a coarser sampling
    // interval remain visible as the listener moves along the same wall.
    constexpr float probeCos = .997858923f;
    constexpr float probeSin = .065403129f;
    direction = {1, 0, 0};
    for (unsigned i = 0; i < 3 * sectors; ++i) {
        const float span = spans[((i + 1) / 3) % sectors];
        const float distance = span > 0
            ? clamp(span + 1050.f, 1000.f, 12000.f) : clamp(typicalWall + 1400.f, 1800.f, 12000.f);
        const float elevations[]{0.f, .05f, -.05f, .08f, -.08f, .16f, -.16f, .25f, -.25f,
                                .34f, -.34f, .44f, -.44f, .55f, -.55f, .74f, -.74f};
        for (const float elevation : elevations) {
            const Point3 slope{direction.x, elevation, direction.z};
            float far = distance;
            Point3 end = add(ears, scale(slope, far));
            if (blocked(w, ears, end, 0)) continue;
            float near = 0;
            // A clear ray can first enter another covered room or pass
            // beneath an eave before reaching the exterior.
            while (roofAt(w, t, end) && far < 12000.f) {
                near = far;
                far = clamp(far + 2400.f, far, 12000.f);
                end = add(ears, scale(slope, far));
                if (blocked(w, ears, end, 0)) {
                    far = firstSurface(w, t, ears, slope, far, 0) - t.endpointGap;
                    end = add(ears, scale(slope, far));
                    break;
                }
            }
            if (far <= near || roofAt(w, t, end)) continue;
            for (unsigned step = 0; step < 5; ++step) {
                const float mid = (near + far) * t.half;
                if (roofAt(w, t, add(ears, scale(slope, mid)))) near = mid;
                else far = mid;
            }
            const float entry = (near + far) * t.half;
            const Point3 lateral{-direction.z, 0, direction.x};
            const Point3 across = add(ears, scale(slope, entry));
            const Aperture opening = measureOpening(w, t, across, direction, lateral);
            if (!(opening.area > 0)) continue;
            const float range = length(sub(opening.center, ears)) * t.millimeter;
            // Equivalent circular aperture. This has the proper
            // near limit and reduces to projected area / distance² afar.
            const float radius2 = opening.area * .31830989f;
            const float hypotenuse = __builtin_sqrtf(range * range + radius2);
            const float solid = 2.f * opening.area / (hypotenuse * (hypotenuse + range));
            unsigned match = 0;
            for (; match < openingCount; ++match) {
                const Aperture& known = openings[match].aperture;
                const float tolerance = 320.f + 310.f * clamp(known.width + opening.width, 0, 5);
                const Point3 shift = sub(known.center, opening.center);
                if (dot(shift, shift) < tolerance * tolerance) break;
            }
            if (match < openingCount) {
                if (solid > openings[match].solidAngle) openings[match] = {opening, solid};
            } else if (openingCount < 16) {
                openings[openingCount++] = {opening, solid};
            }
            // One sample per bearing. Bearings overlapping a previously
            // measured opening share the same energy contribution.
            break;
        }
        direction = {direction.x * probeCos - direction.z * probeSin, 0,
                     direction.z * probeCos + direction.x * probeSin};
    }
    float openArea = 0;
    for (unsigned i = 0; i < openingCount; ++i) {
        const Point3 delta = sub(openings[i].aperture.center, ears);
        const float distance = length(delta);
        if (distance <= 1.f) continue;
        solidAngle += openings[i].solidAngle;
        openArea += openings[i].aperture.area;
        arrivals = add(arrivals, scale(delta, openings[i].solidAngle / distance));
    }
    state.solidAngle = solidAngle;
    state.ambientDirection = solidAngle > 0 ? scale(arrivals, 1.f / solidAngle) : Point3{};
    // The authored stereo bed sets the level. Calibrate its low-angle gain
    // and approach the exterior reference continuously at one open hemisphere.
    const float apertureAngle = clamp(solidAngle, 0, 6.2831853f);
    state.ambientGain = __builtin_sqrtf(apertureAngle / (2.f + .6816901f * apertureAngle));
    state.floorArea = area * t.millimeter * t.millimeter;
    state.roomVolume = state.floorArea * height;
    const float surface = 2.f * state.floorArea + perimeter * t.millimeter * height;
    openFraction = surface > 0 ? clamp(openArea / surface, 0, .85f) : 0;
    return surface > 0 && state.roomVolume > 0 ? state.roomVolume / surface : fallback;
}

extern "C" void re4room(const Point3* listener, const AcousticWorld& w, const AcousticTuning& t) {
    AcousticRoom& room = w.state->space;
    if (!listener || !valid(*listener)) {
        room.wet = 0;
        room.initialized = 0;
        w.state->ambientGain = 1;
        w.state->ambientDirection = {};
        return;
    }
    const unsigned now = w.tick();
    if (room.initialized && room.room == w.room && now - room.time < 120 &&
        dot(sub(room.origin, *listener), sub(room.origin, *listener)) < 62500.f) return;
    room.origin = *listener;
    room.time = now;
    room.room = w.room;
    room.initialized = 1;
    const Point3 ears = add(*listener, {0, t.head, 0});
    float spans[3] = {};
    float nearest = t.roomRange;
    unsigned sides = 0;
    bool ground = false;
    for (unsigned side = 0; side < 6; ++side) {
        const unsigned axis = side / 2;
        const float sign = side & 1 ? -t.one : t.one;
        const Point3 direction = axis == 0 ? Point3{sign, 0, 0}
                               : axis == 1 ? Point3{t.millimeter * t.endpointGap, sign, 0}
                                           : Point3{0, 0, sign};
        const float range = axis == 1 ? (side & 1 ? t.roomFloorRange : t.roofRange) : t.roomRange;
        const unsigned selector = axis == 1 ? 0 : 0x80;
        const bool hit = blocked(w, ears, add(ears, scale(direction, range)), selector);
        if (side == 2) {
            const bool nearLeft = roofAt(w, t, add(ears, {650, 0, 300}));
            const bool nearRight = roofAt(w, t, add(ears, {-350, 0, -650}));
            room.roof = hit || (nearLeft && nearRight);
        }
        if (side == 3) ground = hit;
        const float distance = hit ? firstSurface(w, t, ears, direction, range, selector) : range;
        spans[axis] += distance * t.millimeter;
        if (hit && axis != 1) {
            ++sides;
            if (distance < nearest) nearest = distance;
        }
    }
    // Diagonal probes measure reflectors missed by the principal axes and
    // distinguish sparse returns from distributed energy outdoors.
    const Point3 diagonals[] = {{.707107f,0,.707107f}, {-.707107f,0,.707107f},
                               {.707107f,0,-.707107f}, {-.707107f,0,-.707107f}};
    float energy = 0, firstMoment = 0, secondMoment = 0;
    for (Point3 direction : diagonals) {
        if (!blocked(w, ears, add(ears, scale(direction, t.roomRange)), 0x80)) continue;
        const float range = firstSurface(w, t, ears, direction, t.roomRange, 0x80);
        const float delay = range / (t.half * t.airSpeed);
        const float falloff = 3500.f / (range + 3500.f);
        const float weight = falloff * falloff;
        energy += weight;
        firstMoment += weight * delay;
        secondMoment += weight * delay * delay;
        if (range < nearest) nearest = range;
        ++sides;
    }
    // An unobstructed landscape still has a ground return if the downward
    // sample intersects the physical ground. It has no diffuse room tail.
    const float firstReturn = energy > 0 ? firstMoment / energy : 0.f;
    const float variance = energy > 0 ? secondMoment / energy - firstReturn * firstReturn : 0.f;
    const float spread = __builtin_sqrtf(variance > 0 ? variance : 0.f);
    const bool enclosed = room.roof && sides >= 4;
    const float areaXY = spans[0] * spans[1];
    const float areaXZ = spans[0] * spans[2];
    const float areaYZ = spans[1] * spans[2];
    const float boxRatio = areaXY * spans[2] * t.half / (areaXY + areaXZ + areaYZ);
    float openFraction = 0;
    const float volumeToArea = sampleEnclosure(w, t, ears, spans[1], enclosed, boxRatio, openFraction);
    const float meanPath = volumeToArea / (t.half * t.half);
    const float reflectivity = clamp(energy + sides * .11f + (ground ? .42f : .20f), 0, 1);
    const float enclosedAmount = enclosed ? clamp(sides / 8.f, .5f, 1.f) : 0.f;
    // Equivalent absorption includes the open part of the enclosure. Use
    // the Eyring denominator with a nominal material absorption of 0.24.
    const float absorption = .24f + .76f * openFraction;
    const float x = absorption / (2.f - absorption);
    const float square = x * x;
    const float logLoss = 2 * x * (1 + square / 3 + square * square / 5);
    room.decay = enclosed
        ? clamp(.161f * volumeToArea * (.62f + .38f * enclosedAmount) / logLoss,
                t.closedDecayMin, t.closedDecayMax)
        : clamp(t.openDecay + spread * .004f + (room.roof ? .18f : .09f) * reflectivity, .12f, .72f);
    room.earlyMs = clamp(sides ? nearest / t.airSpeed / t.half : 2.f * t.head / t.airSpeed,
                         t.earlyMin, t.earlyMax);
    room.lateMs = enclosed ? clamp(meanPath / (t.airSpeed * t.millimeter), t.earlyMin, t.earlyMax)
                           : clamp(firstReturn - room.earlyMs + spread, 4.f, 68.f);
    room.density = enclosed ? t.densityMax : 25.f + 50.f * reflectivity;
    room.wet = enclosed ? t.closedWet
                        : clamp(t.openWet * reflectivity * 2.f + (room.roof ? .10f : 0.f), 0, .62f);
    w.state->roomProfile = enclosed ? 3 : room.roof ? 2 : sides >= 3 ? 1 : 0;
    w.state->earlySpread = spread;
    w.state->reflectivity = reflectivity;
    ++w.state->roomUpdates;
}

static float apertureEdge(const AcousticWorld& w, const AcousticTuning& t, Point3 at,
                          Point3 axis, Point3 depth) {
    float open = 0;
    float closed = 120.f;
    while (closed <= 1920.f) {
        const Point3 center = add(at, scale(axis, closed));
        if (blocked(w, sub(center, depth), add(center, depth), 0)) break;
        open = closed;
        closed *= 2;
    }
    if (open == 1920.f) return open;
    for (unsigned sample = 0; sample < 4; ++sample) {
        const float step = (open + closed) * t.half;
        const Point3 center = add(at, scale(axis, step));
        if (blocked(w, sub(center, depth), add(center, depth), 0)) closed = step;
        else open = step;
    }
    return open;
}

// Integrate three horizontal sections across the aperture. The opposing
// rays test the passage through its depth, including jambs and obstructions.
static Aperture measureOpening(const AcousticWorld& w, const AcousticTuning& t, Point3 at,
                               Point3 across, Point3 lateral) {
    const Point3 depth = scale(across, 450.f);
    if (blocked(w, sub(at, depth), add(at, depth), 0)) return {};
    const float up = apertureEdge(w, t, at, {0, 1, 0}, depth);
    const float down = apertureEdge(w, t, at, {0, -1, 0}, depth);
    const float slice = (up + down) / 3.f;
    float widthSum = 0;
    Point3 moment{};
    for (unsigned band = 0; band < 3; ++band) {
        const float height = (band + t.half) * slice - down;
        const Point3 row = add(at, {0, height, 0});
        if (blocked(w, sub(row, depth), add(row, depth), 0)) continue;
        const float left = apertureEdge(w, t, row, lateral, depth);
        const float right = apertureEdge(w, t, row, scale(lateral, -1), depth);
        const float width = left + right;
        widthSum += width;
        const Point3 offset = add({0, height, 0}, scale(lateral, (left - right) * t.half));
        moment = add(moment, scale(offset, width));
    }
    if (!(widthSum > 0)) return {};
    return {add(at, scale(moment, 1.f / widthSum)),
            widthSum * slice * t.millimeter * t.millimeter, widthSum * t.millimeter / 3.f};
}

extern "C" void re4path(const Point3* source, const AcousticWorld& w, const AcousticTuning& t,
                         AcousticPath& result) {
    result.kind = 0;
    result.gain = t.one;
    result.length = result.apertureArea = 0;
    if (!source || !w.listener || !valid(*source) || !valid(*w.listener)) return;
    const Point3 listener = add(*w.listener, {0, t.head, 0});
    result.arrival = *source;
    const unsigned now = w.tick();
    for (const AcousticSample& cached : w.state->samples) {
        if (cached.initialized && cached.room == w.room && now - cached.time < 32 &&
            dot(sub(cached.listener, listener), sub(cached.listener, listener)) < 14400.f &&
            dot(sub(cached.source, *source), sub(cached.source, *source)) < 14400.f) {
            result = cached.result;
            return;
        }
    }
    const Point3 delta = sub(*source, listener);
    const float direct = length(delta);
    result.length = direct;
    if (direct > t.endpointGap) {
        const Point3 direction = scale(delta, t.one / direct);
        const Point3 end = sub(*source, scale(direction, t.endpointGap * t.half));
        if (blocked(w, listener, end, 0x80)) {
            AcousticRoom& room = w.state->space;
            const bool roomSample = room.initialized && room.room == w.room &&
                dot(sub(room.origin, *w.listener), sub(room.origin, *w.listener)) < t.roofRange * t.endpointGap;
            const bool roofedListener = roomSample ? room.roof != 0 : roofAt(w, t, listener);
            const bool roofedSource = roofAt(w, t, end) &&
                                       roofAt(w, t, add(end, {300, 0, -350}));
            const bool outdoors = !roofedListener && !roofedSource;
            const bool boundary = roofedListener != roofedSource;
            result.kind = 1;
            result.gain = outdoors ? .33f : boundary ? t.externalWall : t.internalWall;
            const float horizontal = __builtin_sqrtf(delta.x * delta.x + delta.z * delta.z);
            if (horizontal > t.endpointGap) {
                const float wallDistance = firstSurface(w, t, listener, direction, direct, 0x80);
                const Point3 crossing = add(listener, scale(direction, wallDistance));
                const Point3 behind = add(crossing, scale(direction, t.endpointGap * 4));
                if (direct - wallDistance > t.endpointGap * 5 && blocked(w, behind, end, 0x80))
                    result.gain *= outdoors ? .72f : boundary ? .55f : t.internalWall;
                const float coveredGain = result.gain;
                const Point3 lateral{delta.z / horizontal, 0, -delta.x / horizontal};
                const Point3 across{delta.x / horizontal, 0, delta.z / horizontal};
                const Point3 depth = scale(across, 450.f);
                float shortest = direct + t.roomRange;
                // Near apertures get samples both above and below the direct
                // intersection, including gaps outside the camera's view.
                const unsigned steps = direct > 48000.f ? 3 : 5;
                for (unsigned i = 0; i <= steps; ++i) {
                    for (unsigned side = 0; side < (i ? 2u : 1u); ++side) {
                        const float step = i ? t.apertureOffsets[i - 1] : 0;
                        const float offset = side ? -step : step;
                        const Point3 at = add(crossing, scale(lateral, offset));
                        for (unsigned level = 0; level < (outdoors ? 4u : 3u); ++level) {
                            if (i == 0 && level == 0) continue;
                            const float rise = level == 0 ? 0 : level == 1 ? t.apertureRise
                                : level == 3 ? 1850.f : i ? -t.apertureRise : 2 * t.apertureRise;
                            const Point3 point = add(at, {0, rise, 0});
                            const Point3 incoming = sub(point, listener);
                            const Point3 outgoing = sub(end, point);
                            const float first = length(incoming);
                            const float second = length(outgoing);
                            const unsigned selector = rise != 0 ? 0 : 0x80;
                            if (first <= t.endpointGap || second <= t.endpointGap || first + second >= shortest ||
                                blocked(w, listener, point, selector) || blocked(w, point, end, selector)) continue;
                            // Require a continuous opening beside the candidate ray.
                            const Point3 test = add(point, {0, t.endpointGap, 0});
                            if (blocked(w, listener, test, selector) || blocked(w, test, end, selector)) continue;
                            if (!outdoors && blocked(w, sub(point, depth), add(point, depth), 0)) continue;
                            shortest = first + second;
                            const float bend = clamp(dot(incoming, outgoing) / (first * second), -t.one, t.one);
                            const float diffraction = t.apertureLoss + (bend + t.one) * t.half * (t.one - t.apertureLoss);
                            result.arrival = point;
                            result.length = shortest;
                            result.gain = diffraction * (direct + t.pathNear) / (shortest + t.pathNear);
                            result.kind = outdoors ? 3 : 2;
                        }
                    }
                    if (i && result.kind >= 2 && shortest - direct < t.apertureOffsets[i - 1]) break;
                }
                if (result.kind == 2) {
                    result.apertureArea = measureOpening(w, t, result.arrival, across, lateral).area;
                    const float a = result.apertureArea;
                    if (a > 0) {
                        const float apertureGain = voiceTransmission(a, length(sub(result.arrival, listener)),
                                                                     length(sub(result.arrival, *source)));
                        // Opening a narrow gap cannot reduce the residual wall transmission.
                        result.gain = clamp(result.gain * apertureGain, coveredGain, t.one);
                        w.state->openingLoss = apertureGain;
                    } else {
                        result = {*source, coveredGain, 1, direct, 0};
                    }
                }
            }
        } else {
            const AcousticRoom& room = w.state->space;
            if (room.initialized && room.room == w.room && direct > 1600.f &&
                (room.roof != 0) != roofAt(w, t, end)) {
                // An aligned opening provides an uninterrupted path. Use the
                // roof transition to look for the narrow cross section nearby.
                float near = 0, far = direct;
                for (unsigned step = 0; step < 6; ++step) {
                    const float distance = (near + far) * t.half;
                    if (roofAt(w, t, add(listener, scale(direction, distance))) == (room.roof != 0))
                        near = distance;
                    else
                        far = distance;
                }
                const float horizontal = __builtin_sqrtf(delta.x * delta.x + delta.z * delta.z);
                if (horizontal > t.endpointGap) {
                    const Point3 lateral{delta.z / horizontal, 0, -delta.x / horizontal};
                    const Point3 across{delta.x / horizontal, 0, delta.z / horizontal};
                    const Point3 entry = add(listener, scale(direction, (near + far) * t.half));
                    const float area = measureOpening(w, t, entry, across, lateral).area;
                    if (area > 0 && area < 8.f) {
                        result.kind = 2;
                        result.arrival = entry;
                        result.apertureArea = area;
                        const float first = length(sub(entry, listener));
                        result.gain = voiceTransmission(area, first, direct - first);
                        w.state->openingLoss = result.gain;
                    }
                }
            }
        }
    }
    switch (result.kind) {
        case 1: ++w.state->walls; break;
        case 2: ++w.state->openings; break;
        case 3: ++w.state->exteriorDiffractions; break;
        default: ++w.state->direct; break;
    }
    AcousticSample& next = w.state->samples[w.state->next++ & 31];
    next.source = *source;
    next.listener = listener;
    next.result = result;
    next.time = now;
    next.room = w.room;
    next.initialized = 1;
}

extern "C" void re4verb(void* voice, const AcousticWorld& w, const AcousticTuning& t,
                         const ReverbParameters& defaults, float* outputGain) {
    AcousticState& state = *w.state;
    AcousticRoom& room = state.space;
    // A stereo atmosphere cue contains both local room tone and exterior
    // detail. Only the directional component follows the measured opening.
    const float exterior = room.initialized ? state.ambientGain : 1.f;
    const float targetAmbient = __builtin_sqrtf(.16f + .84f * exterior * exterior);
    float pan = 0;
    if (w.viewForward) {
        const Point3 forward{w.viewForward[0], 0, w.viewForward[8]};
        const float horizontal = length(forward);
        if (horizontal > .0001f && horizontal < 4.f) {
            const Point3 right{forward.z / horizontal, 0, -forward.x / horizontal};
            pan = clamp(dot(state.ambientDirection, right), -1, 1) * .75f * exterior / targetAmbient;
        }
    }
    const unsigned now = w.tick();
    const float elapsed = clamp(static_cast<float>(now - state.ambientTick), 0, 100);
    state.ambientTick = now;
    // The unmodified stereo bed is already playing before the first probe.
    if (!__atomic_load_n(&state.ambientCommand, __ATOMIC_RELAXED)) state.appliedAmbient = 1.f;
    const float time = targetAmbient < state.appliedAmbient ? 560.f : 210.f;
    state.appliedAmbient += (targetAmbient - state.appliedAmbient) * elapsed / (time + elapsed);
    state.appliedBearing += (pan - state.appliedBearing) * elapsed / (180.f + elapsed);
    const unsigned amplitude = static_cast<unsigned>(clamp(state.appliedAmbient, 0.f, 1.f) * 65535 + .5f);
    const unsigned bearing = static_cast<unsigned>((state.appliedBearing + 1.f) * 32767.f + .5f);
    __atomic_store_n(&state.ambientCommand, amplitude | bearing << 16, __ATOMIC_RELAXED);
    const float targetGain = w.listener && room.initialized && room.room == w.room ? room.wet : 0;
    using SetVolume = long (__attribute__((stdcall))*)(void*, float, unsigned);
    using SetEffect = long (__attribute__((stdcall))*)(void*, unsigned, const void*, unsigned, unsigned);
    auto** vtable = *reinterpret_cast<void***>(voice);
    if (room.initialized && state.roomUpdates != state.effectUpdates) {
        ReverbParameters params = defaults;
        const bool first = state.effectUpdates == 0;
        const float blend = first ? t.one : t.smooth;
        state.reverbDecay += (room.decay - state.reverbDecay) * blend;
        state.earlyDelay += (room.earlyMs - state.earlyDelay) * blend;
        state.lateDelay += (room.lateMs - state.lateDelay) * blend;
        state.reverbDensity += (room.density - state.reverbDensity) * blend;
        const float msScale = state.sampleRate >= 8000 && state.sampleRate <= 192000
            ? static_cast<float>(state.sampleRate) / 48000.f : 1.f;
        const float size = room.lateMs * t.millimeter * t.airSpeed * t.feetPerMeter;
        state.roomSize += (size - state.roomSize) * blend;
        params.reflectionDelay = static_cast<unsigned>(clamp(state.earlyDelay / msScale, 0, 300.f));
        params.reverbDelay = static_cast<unsigned char>(clamp(state.lateDelay / msScale, 0, 85.f));
        params.decayTime = state.reverbDecay * msScale;
        params.density = state.reverbDensity;
        params.roomSize = clamp(state.roomSize, t.one, t.densityMax);
        params.earlyDiffusion = static_cast<unsigned char>(4 + 10 * state.reflectivity);
        params.lateDiffusion = static_cast<unsigned char>(5 + 9 * state.reverbDensity / t.densityMax);
        // Keep discrete reflections below the direct speech transient.
        // Long outdoor returns are deliberately quieter than the diffuse tail.
        params.reflectionsGain = -19.f + 8.f * state.reflectivity -
            .12f * clamp(state.earlyDelay - 8.f, 0, 50.f);
        params.reverbGain = state.roomProfile == 3 ? -5.f : -14.f + 5.f * state.reflectivity;
        params.roomFilterHigh = -4.f - 5.f * (t.one - state.reflectivity);
        const long status = reinterpret_cast<SetEffect>(vtable[6])(voice, 0, &params, sizeof(params), 0);
        state.effectError = static_cast<unsigned>(status);
        state.effectUpdates = state.roomUpdates;
    }
    *outputGain += (targetGain - *outputGain) * t.smooth;
    reinterpret_cast<SetVolume>(vtable[12])(voice, *outputGain, 0);
}

template<class T> static T field(const unsigned char* entry, unsigned offset) {
    T value;
    __builtin_memcpy(&value, entry + offset, sizeof(value));
    return value;
}

using CueResult = long (__attribute__((stdcall))*)(void*);
using QueryCue = long (__attribute__((stdcall))*)(void*, unsigned*);
using SetMatrix = long (__attribute__((stdcall))*)(void*, unsigned, unsigned, const float*);

constexpr unsigned cuePlaying = 0x08;
constexpr unsigned cueStopping = 0x10;
constexpr unsigned cueSlots = 96;
constexpr unsigned atmosphereType = 2;

static bool playing(void* cue) {
    unsigned flags = 0;
    const auto methods = *static_cast<void***>(cue);
    return reinterpret_cast<QueryCue>(methods[2])(cue, &flags) >= 0 &&
        (flags & (cuePlaying | cueStopping)) == cuePlaying;
}

extern "C" unsigned re4dup(AcousticState& state, const unsigned char* request,
                            const unsigned char* gameSounds, const NativeCue* cues) {
    constexpr unsigned soundStride = 0x8c;
    const unsigned token = field<unsigned>(request, 0x0c);
    if (!token || token == ~0u) return 0;
    const unsigned short bank = field<unsigned short>(request, 8);
    const unsigned short cue = field<unsigned short>(request, 10);
    for (unsigned i = 0; i < 64; ++i) {
        const unsigned char* sound = gameSounds + i * soundStride;
        if (field<unsigned short>(sound, 0x24) == 0 || field<unsigned>(sound, 0x28) != token ||
            field<unsigned>(sound, 4) != bank || field<unsigned>(sound, 8) != cue) continue;
        const unsigned index = field<unsigned>(sound, 0);
        if (index < cueSlots && cues[index].active == 1 && cues[index].object && playing(cues[index].object)) {
            ++state.duplicateStarts;
            return 1;
        }
    }
    return 0;
}

extern "C" int re4play(AcousticState& state, NativeCue& slot) {
    if (!slot.object) return -1;
    if (playing(slot.object)) {
        ++state.duplicateStarts;
        return slot.index;
    }
    void* object = slot.object;
    const auto methods = *static_cast<void***>(object);
    if (reinterpret_cast<CueResult>(methods[0])(object) >= 0) {
        ++state.starts;
        return slot.index;
    }
    reinterpret_cast<CueResult>(methods[3])(object);
    slot.object = nullptr;
    slot.active = 0;
    slot.index = -1;
    ++state.startErrors;
    return -1;
}

static bool atmosphereMatrix(AcousticState& state, void* cue, unsigned command, unsigned mask) {
    if (mask >> 18) return false;
    const unsigned channels = __builtin_popcount(mask);
    if (!channels || channels > 18 || (channels > 1 && (mask & 3) != 3)) return false;
    const float amplitude = (command & 65535) * (1.f / 65535);
    const float pan = (command >> 16) * (1.f / 32767) - 1;
    const float leftToRight = clamp(pan, 0, 1);
    const float rightToLeft = clamp(-pan, 0, 1);
    float matrix[36]{};
    if (channels == 1) {
        matrix[0] = matrix[1] = amplitude * .7071068f;
    } else {
        matrix[0] = amplitude * __builtin_sqrtf(1 - leftToRight);
        matrix[1] = amplitude * __builtin_sqrtf(leftToRight);
        matrix[channels] = amplitude * __builtin_sqrtf(rightToLeft);
        matrix[channels + 1] = amplitude * __builtin_sqrtf(1 - rightToLeft);
    }
    const auto methods = *static_cast<void***>(cue);
    const long result = reinterpret_cast<SetMatrix>(methods[4])(cue, 2, channels, matrix);
    if (result >= 0) ++state.ambientReads;
    else ++state.ambientErrors;
    return result >= 0;
}

extern "C" void re4atm(AcousticState& state, const unsigned char* midi, const NativeCue* cues, unsigned mask) {
    constexpr unsigned midiStride = 0x94;
    unsigned command = __atomic_load_n(&state.ambientCommand, __ATOMIC_RELAXED);
    if (!command) command = 0x7fffffff; // Before the first geometry update, use the stock stereo image.
    const bool layoutChanged = state.lastSpeakerMask != mask;
    state.lastSpeakerMask = mask;
    for (unsigned i = 0; i < 8; ++i, midi += midiStride) {
        const unsigned index = field<unsigned>(midi, 0);
        if ((field<unsigned short>(midi, 0x4c) & 0x10) == 0 ||
            field<unsigned short>(midi, 0x14) != atmosphereType || index >= cueSlots ||
            cues[index].active != 1 || cues[index].type != atmosphereType ||
            cues[index].bankCue != field<unsigned short>(midi, 8) || !cues[index].object) {
            state.lastAtmosphere[i] = nullptr;
            continue;
        }
        void* object = cues[index].object;
        if (!layoutChanged && state.lastAtmosphere[i] == object && state.lastAmbientCommand[i] == command) continue;
        state.lastAtmosphere[i] = atmosphereMatrix(state, object, command, mask) ? object : nullptr;
        state.lastAmbientCommand[i] = command;
    }
}

extern "C" unsigned re4evt(MotionAudioState& state, const void* actor, unsigned site,
                            float phase, unsigned now) {
    if (!actor || !(phase >= 0 && phase < 100000.f)) return 1;
    MotionSoundEvent* next = state.events;
    for (MotionSoundEvent& event : state.events) {
        if (event.actor == actor && event.site == site) {
            // Fractional animation advances can visit the same authored
            // frame several times. A rewind starts a new visit.
            const bool sameVisit = now - event.tick <= 80 && phase + .001f >= event.phase;
            event.tick = now;
            event.phase = phase;
            if (sameVisit) {
                ++state.repeated;
                return 0;
            }
            next = &event;
            break;
        }
        if (!event.actor || now - event.tick > now - next->tick) next = &event;
    }
    *next = {actor, site, now, phase};
    ++state.accepted;
    return 1;
}

extern "C" unsigned re4fot(MotionAudioState& state, const Point3* source, unsigned cue, unsigned now) {
    if (!source || !valid(*source)) return 1;
    Footstep* next = state.feet;
    for (Footstep& foot : state.feet) {
        if (foot.source == source && foot.cue == cue) {
            const Point3 move = sub(foot.origin, *source);
            if (now - foot.tick <= 56 && dot(move, move) < 360000.f) {
                foot.tick = now;
                foot.origin = *source;
                ++state.repeatedFootsteps;
                return 0;
            }
            next = &foot;
            break;
        }
        if (!foot.source || now - foot.tick > now - next->tick) next = &foot;
    }
    *next = {source, *source, cue, now};
    ++state.footsteps;
    return 1;
}
