// Generate the indexed mountain print shipped with the kernel.
// Run c++ -O2 tools/relief.cpp -o build/relief && build/relief > arm/relief.raw
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>

using namespace std;
constexpr int W = 1024, H = 768;
static uint8_t image[H][W];
static uint32_t colors[256];
static double field[512][512];
static uint32_t state = 111;

static double random_unit() {
    state = state * 1664525u + 1013904223u;
    return (state >> 8) / 16777216.;
}
static double mix(double a, double b, double t) {
    return a + (b - a) * t;
}
static double noise(double x, double z) {
    int a = int(floor(x)), b = int(floor(z));
    x -= a;
    z -= b;
    auto at = [](int i, int j) { return field[i & 511][j & 511]; };
    return mix(mix(at(a, b), at(a + 1, b), x), mix(at(a, b + 1), at(a + 1, b + 1), x), z);
}
static double ridge(double x, double z, double scale, int steps) {
    double y = 0;
    for (int i = 0; i < steps; i++) {
        y += scale * (.44 - abs(noise(x / scale, z / scale)));
        double nx = x * .8 + z * .6;
        z = z * .8 - x * .6;
        x = nx;
        scale *= .51;
    }
    return y;
}
static uint32_t shade(uint32_t a, uint32_t b, double t) {
    uint32_t value = 0;
    for (int shift : {0, 8, 16})
        value |= uint32_t(round(mix((a >> shift) & 255, (b >> shift) & 255, t))) << shift;
    return value;
}
static void column(int x, int y, int bottom, int c) {
    if (x < 0 || x >= W)
        return;
    for (int i = max(0, y); i < min(H, bottom); i++)
        image[i][x] = c;
}
struct Peak {
    double x, y, z, width;
};
static const Peak peaks[] = {
    {-10, 255, 5, 1.1},   {184, 121, 0, .89},    {440, 260, 11, .95},
    {610, 281, 18, 1.3},  {680, 241, 16, .98},   {770, 152, 0, .94},
    {857, 289, 25, 1.06}, {960, 276, -12, 1.35}, {1090, 239, -40, 1.1}};

static double relief(double x, double z) {
    double alt = 600;
    for (Peak p : peaks) {
        double dx = x - p.x + .47 * (z - p.z), dz = z - p.z;
        alt = min(alt, p.y + sqrt(dx * dx + dz * dz * 1.35) / p.width);
    }
    return alt + .25 * z + ridge(x + .55 * z + 23, z * .36 + 47, 84, 6) * .56 +
           ridge(x * 1.45 + .46 * z, z * .65, 20, 5) * .28;
}
static void mountain() {
    // Project overlapping cross-sections front to back. Slopes face the
    // light from the upper left. Steep rock sheds the snow on its ledges.
    for (int i = 0; i < 64; i++) {
        colors[64 + i] = shade(0x34565b, 0x9bb5ae, i / 63.);
        colors[128 + i] = shade(0x96b4b5, 0xfffff2, i / 63.);
    }
    for (int x = 0; x < W; x++) {
        int horizon = H;
        for (int z = 350; z >= -140; z--) {
            double y = relief(x, z);
            int row = int(y);
            if (row >= horizon)
                continue;
            double dx = (relief(x + 4, z) - relief(x - 4, z)) / 8;
            double dz = (relief(x, z + 4) - relief(x, z - 4)) / 8;
            double l = (.68 - .96 * dx + .12 * dz) / sqrt(1 + dx * dx + dz * dz);
            double snowline = 330 - y + ridge(x, z, 46, 6) * 1.9;
            bool snow = snowline > 0 && abs(dx) * .35 + abs(dz - .25) < .4 + snowline * .016;
            double v = .24 + .55 * l + max(0., y - 230) * .0012;
            if (!snow)
                v += noise(x / 22., z / 38.) * .15;
            int band = clamp(int(v * 5), 0, 4) * 15 + int(random_unit() * 4);
            column(x, row, horizon, (snow ? 128 : 64) + band);
            horizon = row;
        }
    }
}
static void forest(int layer, int tint) {
    int ground[W];
    for (int x = 0; x < W; x++) {
        double broad =
            sin(x * .006 + layer * 2.2 + 1.3) * 48 + sin(.015 * x + layer * 4.8) * 17;
        double cut = ridge(x * .74, layer * 63 + 2, 55, 6);
        ground[x] = int(406 + layer * 74 + broad + cut);
        column(x, ground[x], H, tint);
    }
    for (int i = 0; i < 690; i++) {
        int x = int(random_unit() * W);
        int h = int(1 + random_unit() * random_unit() * (3 + layer * layer * 3.4));
        for (int j = 0; j < h; j++) {
            int r = int((.6 + .4 * random_unit()) * j * .20);
            for (int k = -r; k <= r; k++)
                column(x + k, ground[x] - h + j, ground[x] - h + j + 1, tint);
        }
    }
}
int main() {
    for (auto &row : field)
        for (double &n : row)
            n = random_unit() * 2 - 1;
    for (int i = 0; i < 60; i++)
        colors[i] = shade(0x95b7b4, 0xe9e8d5, i / 59.);
    colors[60] = 0xffe7b0;
    colors[61] = 0xb5c8be;
    for (int x = 0; x < W; x++) {
        for (int y = 0; y < H; y++) {
            double distance = hypot(x - 888, y - 166);
            image[y][x] =
                distance < 54 ? 60 : clamp(int((y - 40) * .17 + random_unit() * 3), 0, 59);
        }
        int top = int(300 + 48 * sin(x * .016) + ridge(x, 4, 40, 6));
        column(x, top, H, 61);
    }
    mountain();
    uint32_t pine[] = {0x719691, 0x507e7a, 0x305f5c, 0x214a46, 0x133835};
    for (int i = 0; i < 5; i++) {
        colors[192 + i] = pine[i];
        forest(i, 192 + i);
    }
    for (auto rgb : colors)
        for (int shift : {0, 8, 16, 24})
            putchar((rgb >> shift) & 255);
    fwrite(image, 1, sizeof image, stdout);
}
