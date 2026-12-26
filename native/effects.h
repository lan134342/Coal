#pragma once
#include "paint.h"
#include <array>

// Each glyph is a small collection of round strokes. Corresponding ends and radii
// interpolate even when the mouse changes roles halfway through a transition.
struct Stroke {
    double x = 0, y = 0, u = 0, v = 0, r = 0;
};
using Glyph = std::array<Stroke, 18>;
inline Glyph symbol(int kind) {
    Glyph g{};
    int n = 0;
    auto seg = [&](double x, double y, double u, double v, double r = 1.12) { g[n++] = {x, y, u, v, r}; };
    auto ball = [&](double x, double y, double r) { seg(x, y, x, y, r); };
    auto arrow = [&](double a) {
        double x = cos(a), y = sin(a);
        seg(-11 * x, -11 * y, 11 * x, 11 * y);
        for (double q : {-1., 1.})
            for (double s : {-1., 1.})
                seg(11 * x * q, 11 * y * q, 6.8 * x * q - 4 * s * y, 6.8 * y * q + 4 * s * x);
    };
    auto ring = [&](double x, double y, double radius) {
        for (int i = 0; i < 12; i++) {
            double a = i * PI / 6, b = a + PI / 6;
            seg(x + radius * cos(a), y + radius * sin(a), x + radius * cos(b), y + radius * sin(b));
        }
    };
    switch (kind) {
    case 0:
        ball(0, 0, 4.1);
        break;
    case 1:
        seg(0, -9.6, 0, 9.6);
        for (double sign : {-1., 1.})
            for (double s : {-1., 1.})
                seg(0, sign * 9.5, s * 3.9, sign * 11.1, 1.03);
        break;
    case 2:
        ball(0, 0, 1.45);
        for (int i = 0; i < 4; i++) {
            double a = i * PI / 2;
            seg(4 * cos(a), 4 * sin(a), 11 * cos(a), 11 * sin(a));
        }
        break;
    case 3:
        arrow(0);
        break;
    case 4:
        arrow(PI / 2);
        break;
    case 5:
        arrow(PI / 4);
        break;
    case 6:
        arrow(-PI / 4);
        break;
    case 7:
        arrow(0);
        arrow(PI / 2);
        break;
    case 8:
        seg(0, 0, 0, 21);
        seg(-4, 4, 0, 0);
        seg(4, 4, 0, 0);
        break;
    case 9:
        seg(0, 0, 0, 14, 1.83);
        seg(-5, 11, 1, 18, 1.9);
        seg(1, 18, 6, 18, 2.7);
        seg(3.6, 7, 3.6, 15, 2);
        seg(7, 8, 7, 15, 1.95);
        seg(10, 10, 9, 16, 1.8);
        seg(2, 14, 7, 14, 4);
        break;
    case 10:
        ball(0, 0, 4);
        seg(6, -9, 8, -11);
        seg(8, -11, 11, -11);
        seg(11, -11, 12, -8);
        seg(12, -8, 9, -5);
        ball(9, -1.8, 1.17);
        break;
    case 11:
        seg(-6.2, -6.2, 6.2, 6.2);
        ring(0, 0, 9);
        break;
    case 12:
        ball(0, 0, 4);
        ring(8, -8, 4.65);
        seg(8, -10, 8, -8, .75);
        seg(8, -8, 10, -7, .75);
        break;
    }
    return g;
}
struct PointerMotion {
    Glyph from{}, to{};
    int role = -1;
    double changed = -5, click = -5, previousGain = 0, previousSquash = 0;
    Glyph at(double time) const {
        double u = sm(0, .155, time - changed);
        if (u >= 1)
            return to;
        Glyph result{};
        for (size_t i = 0; i < to.size(); i++) {
            auto a = from[i], b = to[i];
            result[i] = {mix(a.x, b.x, u), mix(a.y, b.y, u), mix(a.u, b.u, u), mix(a.v, b.v, u),
                         mix(a.r, b.r, u)};
        }
        return result;
    }
    void change(int kind, double time) {
        if (kind == role)
            return;
        from = role < 0 ? symbol(kind) : at(time);
        to = symbol(kind);
        changed = time;
        role = kind;
    }
    double gain(double time) const {
        double t = time - click;
        if (t < .109)
            return mix(previousGain, 1, sm(0, .109, t));
        if (t < .244)
            return mix(1, -.14, sm(.109, .244, t));
        if (t < .334)
            return mix(-.14, .052, sm(.244, .334, t));
        return .052 * (1 - sm(.334, .432, t));
    }
    double squash(double time) const {
        double t = time - click;
        if (t < .047)
            return mix(previousSquash, .235, sm(0, .047, t));
        if (t < .121)
            return mix(.235, -.11, sm(.047, .121, t));
        if (t < .23)
            return mix(-.11, .075, sm(.121, .23, t));
        if (t < .318)
            return mix(.075, -.025, sm(.23, .318, t));
        return -.025 * (1 - sm(.318, .422, t));
    }
    void press(double time) {
        previousGain = gain(time);
        previousSquash = squash(time);
        click = time;
    }
    bool active(double t) const { return t - click < .46 || t - changed < .18; }
    Glyph current(double time) const {
        Glyph g = at(time);
        double f = gain(time);
        double p = sat((time - click) / .39), w = .042 * sq(sin(PI * p)) * (1 - .35 * p);
        double sx = 1 + .18 * f, sy = 1 + .13 * f;
        auto transform = [&](double &x, double &y) {
            x *= sx;
            y *= sy;
            double xx = x * cos(w) - y * sin(w), yy = x * sin(w) + y * cos(w);
            x = xx;
            y = yy;
        };
        for (auto &s : g) {
            transform(s.x, s.y);
            transform(s.u, s.v);
            s.r *= 1 + f * (.32 + .48 * sm(2.7, 4, s.r));
        }
        return g;
    }
};
struct Raster {
    int w = 0, h = 0;
    double scale = 1;
    std::vector<Pixel> pixels;
    std::vector<float> cover;
    void reset(int width, int height, double dpi = 1) {
        w = width;
        h = height;
        scale = dpi;
        pixels.assign(w * h, Pixel{});
        cover.resize(w * h);
    }
    void clear() { std::fill(pixels.begin(), pixels.end(), Pixel{}); }
    void pointer(const PointerMotion &motion, double time) {
        clear();
        auto g = motion.current(time);
        double elapsed = time - motion.click;
        if (motion.role == 0 && elapsed >= 0 && elapsed < .45) {
            double press = sat((elapsed - .046) / .365);
            double amp = motion.squash(time) * sm(.04, .145, time - motion.changed);
            double r = g[0].r * scale;
            double rx = r * (1 + amp), ry = r / (1 + amp);
            double inner = 1 - sm(.8, 1., press);
            double ring = (6.25 + 10.5 * (1 - pow(1 - press, 2.8))) * scale;
            double opacity = .50 * sm(0, .19, press) * (1 - sm(.22, 1, press));
            for (int y = 0; y < h; y++)
                for (int x = 0; x < w; x++) {
                    int idx = y * w + x;
                    double dx = x - w / 2, dy = y - h / 2;
                    double d = abs(len(dx, dy) - ring);
                    over(idx, sat((.95 + .6 * inner) * scale + .5 - d) * opacity * .8, 0xffffff);
                    over(idx, sat((.37 + .44 * inner) * scale + .5 - d) * opacity, 0x060606);
                    if (time - motion.changed >= .155) {
                        double e = (1 - len(dx / rx, dy / ry)) * r;
                        over(idx, sat(e + 1.08 * scale + .5), 0xffffff);
                        over(idx, sat(e + .5), 0x000000);
                    }
                }
            if (time - motion.changed >= .155)
                return;
        }
        glyph(g, 0, 0xffffff, 1, false);
    }
    void over(int i, double a, int rgb) {
        if (a <= 0)
            return;
        auto &p = pixels[i];
        double v = 1 - a;
        p = {uint8_t((rgb & 255) * a + p.b * v + .5), uint8_t(((rgb >> 8) & 255) * a + p.g * v + .5),
             uint8_t(((rgb >> 16) & 255) * a + p.r * v + .5), uint8_t(255 * a + p.a * v + .5)};
    }
    void glyph(const Glyph &g, int ink = 0, int border = 0xffffff, double opacity = 1, bool erase = true) {
        if (erase)
            clear();
        std::fill(cover.begin(), cover.end(), -100.f);
        for (auto s : g) {
            if (s.r < .025)
                continue;
            double x0 = w / 2 + s.x * scale, y0 = h / 2 + s.y * scale, x1 = w / 2 + s.u * scale,
                   y1 = h / 2 + s.v * scale;
            double dx = x1 - x0, dy = y1 - y0, inv = 1 / max(.00001, dx * dx + dy * dy), r = s.r * scale;
            double pad = r + 1.3 * scale + 1;
            int left = max(0, int(min(x0, x1) - pad)), right = min(w - 1, int(max(x0, x1) + pad));
            int top = max(0, int(min(y0, y1) - pad)), bottom = min(h - 1, int(max(y0, y1) + pad));
            for (int y = top; y <= bottom; y++)
                for (int x = left; x <= right; x++) {
                    double u = x - x0, v = y - y0, t = sat((u * dx + v * dy) * inv);
                    double edge = r - len(u - t * dx, v - t * dy);
                    if (s.r < .8)
                        edge -= scale * (1 - sm(.02, .8, s.r)) * 1.4;
                    auto &a = cover[y * w + x];
                    a = max(a, float(edge));
                }
        }
        for (int i = 0; i < w * h; i++) {
            double d = cover[i];
            if (d < -2 * scale)
                continue;
            over(i, sat(d + 1.08 * scale + .5) * opacity, border);
            over(i, sat(d + .5) * opacity, ink);
        }
    }
    void pulse(double progress) {
        if (progress < 0 || progress >= 1)
            return;
        clear();
        pulseOverlay(progress);
    }
    void pulseOverlay(double progress) {
        if (progress < 0 || progress >= 1)
            return;
        double r = (4.8 + 10 * (1 - pow(1 - progress, 2))) * scale;
        double a = .78 * (1 - sm(.08, 1, progress));
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                double d = abs(len(x - w / 2, y - h / 2) - r);
                over(y * w + x, sat(1.63 * scale + .5 - d) * a * .75, 0xffffff);
                over(y * w + x, sat(.79 * scale + .5 - d) * a, 0x090909);
            }
    }
    void bracket(double side, double strength, double half, double ox = 0, double oy = 0) {
        double k = strength;
        double z = half * (.58 + .42 * k), x = ox + side * (1 - k) * 2.3,
               u = x - side * min(3., half * .31) * k;
        Glyph g{};
        g[0] = {x, oy - z, x, oy + z, .85};
        g[1] = {u, oy - z, x, oy - z, .85};
        g[2] = {u, oy + z, x, oy + z, .85};
        glyph(g, 0x171510, 0xffffff, k);
        g = {};
        g[0] = {x, oy + z + .85, x, oy + z + .85, 1.9 * k};
        glyph(g, 0xffbf2c, 0x241c10, k, false);
    }
    void sweep(double u, bool reverse) {
        clear();
        double end = sm(0, .66, u), begin = sm(.32, 1, u);
        for (int x = 0; x < w; x++) {
            double p = (reverse ? w - x - .5 : x + .5) / w;
            double opacity = sat((end - p) * w + .5) * sat((p - begin) * w + .5) * (1 - sm(.74, 1, u));
            for (int y = 0; y < h; y++) {
                double dy = abs(y - (h - 1) * .5);
                over(y * w + x, sat(2 * scale - dy) * .72 * opacity, 0x271b0c);
                over(y * w + x, sat(1.25 * scale - dy) * opacity, 0xffbd28);
            }
        }
    }
};
