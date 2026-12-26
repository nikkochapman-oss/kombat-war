/* Per-pixel work for the texture maker (texkit.py), which compiles this file the first time it is needed.
   Every picture is a square of `size` pixels whose edges meet: what leaves on one side comes back on the other. */
#include <math.h>
#include <stdlib.h>

static inline int wrap(int i, int size) { i %= size; return i < 0 ? i + size : i; }

static inline float hash(int x, int y, int salt) {
    unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u + (unsigned)salt * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float)((h ^ (h >> 16)) & 0xffffff) / 16777215.0f;
}

/* Puts one point of a splat down if it lies above what is there already. */
static inline void put(float *height, float *colour, int at, float z, const float *rgb, float shade) {
    if (z <= height[at]) return;
    height[at] = z;
    for (int k = 0; k < 3; k++) colour[3 * at + k] = rgb[k] * shade;
}

/* Blades of grass, straws, twigs. Eleven numbers each: x, y, angle, length, width, curl (radians over the length), height at the
   root, height at the tip, red, green, blue. Lengths in pixels. `taper` 1 ends in a point, 0 stays wide. */
void blades(float *height, float *colour, int size, int count, const float *blade, float taper, float round) {
    for (int n = 0; n < count; n++, blade += 11) {
        float x = blade[0], y = blade[1], length = blade[3], wide = blade[4];
        int steps = (int)(length * 1.6f) + 1;
        float step = length / steps;
        for (int i = 0; i <= steps; i++) {
            float along = (float)i / steps, angle = blade[2] + blade[5] * along, c = cosf(angle), s = sinf(angle);
            float half = .5f * wide * (1 - taper * along * along);
            float z = blade[6] + (blade[7] - blade[6]) * along, tone = .82f + .3f * along;
            for (float across = -half; across <= half; across += .6f) {
                float t = half > .01f ? across / half : 0;
                int px = wrap((int)floorf(x - s * across), size), py = wrap((int)floorf(y + c * across), size);
                put(height, colour, py * size + px, z + round * wide * (1 - t * t), blade + 8, tone * (1 - .22f * t * t + .1f * t));
            }
            x += c * step; y += s * step;
        }
    }
}

/* Pebbles, clods, brick crumbs. Nine numbers each: x, y, radius, flatness (0 to 1), angle, height above the ground, red, green, blue.
   Each has its own bumpy outline and a few flat facets. */
void stones(float *height, float *colour, const float *ground, int size, int count, const float *stone, float rough) {
    for (int n = 0; n < count; n++, stone += 9) {
        float cx = stone[0], cy = stone[1], radius = stone[2], c = cosf(stone[4]), s = sinf(stone[4]);
        float lobe[3], tilt_x = hash(n, 1, 7) - .5f, tilt_y = hash(n, 2, 7) - .5f;
        for (int k = 0; k < 3; k++) lobe[k] = hash(n, k, 3) * 6.283f;
        int reach = (int)(radius * 1.4f) + 1;
        float base = ground[wrap((int)cy, size) * size + wrap((int)cx, size)];
        for (int j = -reach; j <= reach; j++) for (int i = -reach; i <= reach; i++) {
            float u = (i * c + j * s) / radius, v = (j * c - i * s) / (radius * stone[3]);
            float away = sqrtf(u * u + v * v);
            if (away > 1.4f) continue;
            float turn = atan2f(v, u), edge = 1;
            for (int k = 0; k < 3; k++) edge += rough * sinf(turn * (k + 2) + lobe[k]) / (k + 1);
            float r = away / edge;
            if (r >= 1) continue;
            float dome = sqrtf(1 - r * r), flat = fminf(dome, .72f + .35f * (tilt_x * u + tilt_y * v));
            int px = wrap((int)cx + i, size), py = wrap((int)cy + j, size);
            float grain = .88f + .16f * hash(px, py, n) + .22f * (tilt_x * u + tilt_y * v);
            put(height, colour, py * size + px, base + stone[5] * flat, stone + 6, grain * (.72f + .3f * dome));
        }
    }
}

/* How open each point is to the sky, 0 to 1. `height` in pixels. Looks `reach` pixels out in 12 directions. */
void openness(const float *height, float *open, int size, float reach) {
    enum { DIRECTIONS = 12, STEPS = 9 };
    int dx[DIRECTIONS][STEPS], dy[DIRECTIONS][STEPS];
    float away[STEPS];
    for (int i = 0; i < STEPS; i++) away[i] = fmaxf(i + 1, reach * powf((i + 1.0f) / STEPS, 2));
    for (int d = 0; d < DIRECTIONS; d++) for (int i = 0; i < STEPS; i++) {
        dx[d][i] = (int)lroundf(cosf(d * 6.28318f / DIRECTIONS) * away[i]);
        dy[d][i] = (int)lroundf(sinf(d * 6.28318f / DIRECTIONS) * away[i]);
    }
    for (int y = 0; y < size; y++) for (int x = 0; x < size; x++) {
        float here = height[y * size + x], sum = 0;
        for (int d = 0; d < DIRECTIONS; d++) {
            float steepest = 0;
            for (int i = 0; i < STEPS; i++) {
                float rise = (height[wrap(y + dy[d][i], size) * size + wrap(x + dx[d][i], size)] - here) / away[i];
                if (rise > steepest) steepest = rise;
            }
            sum += 1 - steepest / sqrtf(1 + steepest * steepest);
        }
        open[y * size + x] = sum / DIRECTIONS;
    }
}

/* Lets every value run down the picture and fade, as rain does with rust: each row keeps `keep` of the row above. */
void run_down(float *value, int size, float keep) {
    for (int x = 0; x < size; x++) {
        float carried = 0;
        for (int y = 0; y < 2 * size; y++) {                 /* twice round, so that the bottom runs on at the top */
            float *here = value + (y % size) * size + x;
            carried *= keep;
            if (*here > carried) carried = *here;
            else if (y >= size) *here = carried;
        }
    }
}
