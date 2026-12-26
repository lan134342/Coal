#pragma once
#include "motion.h"
#include <vector>
#include <cstdint>
struct Pixel {
    uint8_t b, g, r, a;
};
struct Paint {
    // Only the small area around the pet is rasterized. All colors are premultiplied BGRA.
    int w = 0, h = 0, W = 0, H = 0;
    double scale = 1, R = 2, ox = 0, oy = 0, shift = 0;
    std::vector<float> depth;
    std::vector<uint8_t> label;
    std::vector<Pixel> pixels;
    std::vector<float> shadow;
    V contact;
    void resize(double s) {
        scale = s;
        R = s * 2;
        w = 2 * int(ceil(93 * s));
        h = int(ceil(150 * s));
        W = w * 2;
        H = h * 2;
        depth.resize(W * H);
        label.resize(W * H);
        pixels.resize(w * h);
        shadow.resize(w * h);
    }
    V screen(V p) const { return p.project() * R + V{ox, oy, 0}; }
    void capsule(V p, V q, double r0, double r1, int id) {
        V u = screen(p), v = screen(q);
        float x0 = float(u.x), y0 = float(u.y), z0 = float(u.z);
        float dx = float(v.x - u.x), dy = float(v.y - u.y), dz = float(v.z - u.z);
        float r = float(r0 * R), s = float(r1 * R), dr = s - r, A = dx * dx + dy * dy - dr * dr;
        int x1 = max(2, int(x0 + min(-r, dx - s))), x2 = min(W - 3, int(x0 + max(r, dx + s) + 1));
        int y1 = max(2, int(y0 + min(-r, dy - s))), y2 = min(H - 3, int(y0 + max(r, dy + s) + 1));
        float inv = A > .00001f ? 1 / A : 0, f = inv ? dz * sqrtf(inv / (A + dz * dz)) : 0;
        for (int y = y1; y <= y2; y++) {
            float b = y - y0, bq = r * r - b * b, bc = b * dy + r * dr;
            for (int x = x1, i = y * W + x1; x <= x2; x++, i++) {
                float a = x - x0, k = bq - a * a, B = bc + a * dx, z = -10000;
                if (inv) {
                    float peak = k + B * B * inv;
                    if (peak <= 0)
                        continue;
                    float t = B * inv + f * sqrtf(peak);
                    if (t <= 0) {
                        if (k > 0)
                            z = z0 + sqrtf(k);
                    } else if (t >= 1) {
                        float disc = k + 2 * B - A;
                        if (disc > 0)
                            z = z0 + dz + sqrtf(disc);
                    } else
                        z = z0 + dz * t + sqrtf(max(0.f, k + t * (2 * B - A * t)));
                } else {
                    if (k > 0)
                        z = z0 + sqrtf(k);
                    if (k + 2 * B > A)
                        z = max(z, z0 + dz + sqrtf(k + 2 * B - A));
                }
                if (z > depth[i]) {
                    depth[i] = z;
                    label[i] = uint8_t(id);
                }
            }
        }
    }
    void patch(double x, double y, double rx, double ry, double strength, double a = 0) {
        if (strength < .002)
            return;
        double cx = ox * .5 + x * scale, cy = oy * .5 + y * scale, co = cos(a) / scale, si = sin(a) / scale;
        int l = max(0, int(cx - rx * scale - 1)), r = min(w, int(cx + rx * scale + 2));
        double half = scale * (abs(sin(a)) * rx + ry);
        for (int j = max(0, int(cy - half - 1)); j < min(h, int(cy + half + 2)); j++)
            for (int i = l; i < r; i++) {
                double u = i + .25 - cx, v = j + .25 - cy;
                double d = sq((u * co + v * si) / rx) + sq((v * co - u * si) / ry);
                if (d < 1) {
                    float &b = shadow[j * w + i];
                    b += float((1 - b) * strength * sq(1 - d));
                }
            }
    }
    void render(const Cat &c, double dx = 0, double dy = 0) {
        ox = w + dx * 2 - .5;
        oy = 116 * R + dy * 2 - .5;
        std::fill(depth.begin(), depth.end(), -10000.f);
        std::fill(label.begin(), label.end(), uint8_t(0));
        std::fill(shadow.begin(), shadow.end(), 0.f);
        double tuck = max(c.curl, c.sleep), radius = 18.15 - .85 * tuck;
        V ears[2][4];
        for (int j = 0; j < 2; j++) {
            double sign = j ? 1 : -1;
            double twitch = sin(PI * sat((fmod(c.t + sign * .21, 4.25) - .19) / .19));
            double sweep = 2.1 * c.run + c.brake + 1.4 * twitch + 2.6 * c.ear;
            double rear = sm(.13, .93, -sin(c.neck)),
                   fold = c.curl * (.46 + .54 * sm(.07, .43, .5 - .5 * cos(c.barrel)));
            auto make = [&](double x, double y, double z) {
                return c.head + c.across * (sign * x) + c.face * y + c.up * z;
            };
            ears[j][0] = make(7.8, -.8, 8.5);
            ears[j][1] = make(9.4, -1.25 - 3 * fold, 14 - 2 * fold);
            ears[j][2] = make(10.35 + 1.7 * fold, -1.8 - sweep * .5 + 1.6 * rear - 5.5 * fold,
                              20 - 3 * tuck + 1.3 * rear - 3.5 * fold);
            ears[j][3] =
                make(11.2 + 1.3 * twitch + 1.9 * c.ear + 2.35 * fold, -3.2 - sweep + 3.1 * rear - 8.3 * fold,
                     26.35 - 1.7 * c.run - 8 * fold - 3.5 * c.nest - 1.4 * twitch + 3.65 * rear - 2 * c.ear);
        }
        shift = 0;
        auto roll = [&](V p) { return c.spin(p - Z * 22) + Z * (22 + shift); };
        if (c.curl) {
            V pts[16];
            int n = 0;
            double low = 100;
            auto add = [&](V p, double r) {
                p = roll(p) - Z * r;
                pts[n++] = p;
                low = min(low, p.z);
            };
            add(c.head, radius);
            add(c.chest, 13.35);
            add(c.hip, 13.65);
            add(c.belly, 13.9);
            for (auto &leg : c.legs) {
                add(leg.foot, 5.41);
                add(leg.knee, 6.4);
            }
            for (auto &pair : ears) {
                add(pair[2], 5.12);
                add(pair[3], 1.86);
            }
            double total = 0;
            contact = {};
            for (int i = 0; i < n; i++) {
                double k = exp(-(pts[i].z - low) * .53);
                total += k;
                contact = contact + pts[i] * k;
            }
            contact = contact * (1 / total);
            shift = lim(-low + .84 * log(total) - .85, -7, 8) * sm(.04, .83, c.curl);
        }
        V hip = roll(c.hip), chest = roll(c.chest), head = roll(c.head);
        V last = c.hip - flat(c.pelvis, 7.3) + Z * 5.4, prev = roll(last);
        double run = sat(.21 * c.drive + sm(.1, 1, c.run) * .89 + c.stretch * .65) *
                     (.32 + .68 * sm(36, 90, min(c.pos.x, c.w - c.pos.x)));
        double pr = 4.55;
        for (int i = 1; i <= 18; i++) {
            double u = i / 18., yaw = c.pelvis + PI + lim(turn(c.pelvis, c.tail), -1.2, 1.2) * sm(0, .72, u) +
                                      lim(turn(c.tail, c.tip), -1.05, 1.05) * sm(.2, 1, u);
            double wind = sin(c.t * 2.6 - u * 2.75);
            double elevation = mix(1.03 + u * .95 + .18 * wind + .20 * c.wait,
                                   .04 + .63 * u + .16 * sin(c.beat - u * 2.6) + .19 * c.brake, run) +
                               .38 * u * abs(c.back) * run;
            double a = yaw + (.32 * wind + .18 * sin(c.t * 4.4 - u * 2.6) + .29) * u - c.bank * .8 * u +
                       c.back * (.42 + .94 * u);
            double extra = (.17 * wind + .12 * cos(c.t * 2 - u * 2.1) + .08 + .54 * c.back) * u * (1 - run);
            V v = flat(a, cos(elevation), 0, sin(elevation)) + perp(yaw) * extra;
            double wall = c.pos.x + last.x;
            v = v * (1 / max(.0001, v.length()));
            v.x *= sm(0, 16, v.x < 0 ? wall : c.w - wall);
            if (v.z > 0)
                v.z *= sm(2, 12, (c.pos.y + last.y) * P - last.z * C);
            last = last + v * ((42.7 + 2.1 * c.run) / 18);
            double theta = .07 + u * 2.62 + .14 * sin(tau * c.rolling - u), arc = -1.4 + u * 3.95;
            V curled{-c.side * (1.3 + 18.45 * sin(theta)), -14 + 21.5 * u, 22 + 15.2 * cos(theta)};
            V sleeping{18 * cos(arc), 15 * sin(arc), 9 - 3 * u + 3 * cos(arc)};
            V tp = roll(mix(mix(last, curled, c.curl), sleeping, mix(c.sleep, c.nest, .34)));
            double rr = 1.73 + 2.82 * pow(1 - u, 1.58);
            capsule(prev, tp, pr, rr, 4);
            pr = rr;
            prev = tp;
        }
        capsule(hip, roll(c.belly), 13.65, 12.8 + 1.1 * tuck, 1);
        capsule(roll(c.belly), chest, 12.8 + 1.1 * tuck, 13.35, 1);
        capsule(chest, head, 11.9, 10.7, 1);
        patch(0, -.3, mix(16 + .84 * len(25 * cos(c.yaw), 25 * P * sin(c.yaw)), 24, tuck), mix(8.3, 10, tuck),
              .132 / (1 + c.lift * .083), atan2(P * sin(c.yaw), cos(c.yaw)) * (1 - tuck));
        patch(0, 1, 22, 6, .21 * tuck);
        patch(0, 2, 16, 3, .23 * c.sleep);
        if (c.curl) {
            patch(contact.x, contact.y * P, 14, 4.2, .28 * c.curl);
            patch(contact.x, contact.y * P, 9, 2.1, .43 * c.curl);
        }
        for (int i = 0; i < 4; i++) {
            auto &l = c.legs[i];
            bool f = i < 2;
            capsule(roll(l.root), roll(l.knee), f ? 7.65 : 8.6, f ? 6.2 : 6.5, 5 + i);
            capsule(roll(l.knee), roll(l.wrist), f ? 6.2 : 6.5, 5.04, 5 + i);
            V p = roll(l.foot);
            capsule(roll(l.wrist), p, 5.04, 5.41, 5 + i);
            if (l.load > .1 && tuck < .01)
                capsule(p, p + flat(f ? c.chestYaw : c.pelvis, 1.32) - Z * (.53 * l.load), 5.22, 4.98, 5 + i);
            double d = l.height;
            patch(p.x, p.y * P, 12.8 + d * .16, 4.05 + d * .06, .185 * (1 - tuck) / (1 + d * .25));
            patch(p.x, p.y * P, 7.7, 1.82, .54 * l.load);
            patch(p.x, p.y * P, 5, 1, .38 * l.load);
        }
        if (c.toyScale > .01) {
            double r = 7.65 * c.toyScale;
            capsule(c.ball, c.ball, r, r, 12);
            // Slack yarn comes off the underside of the ball and rests on the ground.
            double q = c.toyScale;
            double wave = sin(5.4 * c.toyTime), dir = c.pos.x < 48 ? 1. : -1.;
            V root = c.ball + V{dir * 4.4 * q, 2 * q, -5.6 * q}, prevPoint = root;
            for (int k = 1; k <= 30; k++) {
                double u = k / 30., a = u * PI * 2.42;
                double span = (22 + 1.8 * wave) * u + 4.7 * sin(a);
                double lateral = 7.8 * sin(2 * a * .58 - .8) * sin(u * PI);
                V nextPoint{root.x + dir * span * q - 4 * sin(c.toyTime * 7 - 2 * u) * u * q,
                            root.y + (lateral + 2.1 * sin(a + c.toyTime) + 1.6) * q,
                            mix(root.z, .89, sm(0, .22, u))};
                capsule(prevPoint, nextPoint, .80 * q, .76 * q, 13);
                prevPoint = nextPoint;
            }
            patch(c.ball.x, c.ball.y * P, 10.4 * q, 3.7, .39 * sat(7.65 / max(.01, c.ball.z)) * q);
        }
        capsule(head, head, radius, radius, 2);
        for (auto &e : ears) {
            capsule(roll(e[0]), roll(e[1]), 8.7, 7.18, 3);
            capsule(roll(e[1]), roll(e[2]), 7.18, 5.12, 3);
            capsule(roll(e[2]), roll(e[3]), 5.12, 1.86, 3);
        }
        color(c, head, radius);
    }
    void color(const Cat &c, V head, double radius) {
        V center = screen(head), F = c.spin(c.face).project(), X = c.spin(c.across).project(),
          Y = c.spin(c.up).project();
        double blink = sin(PI * sat((fmod(c.t + 1.07, 3.83) - .02) / .16));
        double wink =
            c.curl * (1 - sm(.1, .26, c.rolling) + sm(.34, .48, c.rolling) * (1 - sm(.59, .8, c.rolling)));
        double lid = max({blink * (1 - c.wave) * (1 - c.curl), sm(.0, .38, c.nest), wink, c.yawn});
        double mouth = max(c.yawn, c.smile);
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                int i = 2 * (y * W + x), j = y * w + x;
                int b = 0, g = 0, r = 0, a = 0;
                if (!(label[i] | label[i + 1] | label[i + W] | label[i + W + 1]) &&
                    (x == 0 || x == w - 1 || y == 0 || y == h - 1 ||
                     !(label[i - 1] | label[i + 2] | label[i - W] | label[i + W * 2] | label[i + W + 2] |
                       label[i + W - 1] | label[i - W + 1] | label[i + W * 2 + 1]))) {
                    pixels[j] = {0, 0, 0, uint8_t(255 * shadow[j])};
                    continue;
                }
                for (int k = 0; k < 4; k++) {
                    int idx = i + (k & 1) + (k >> 1) * W, id = label[idx];
                    if (!id) {
                        bool edge = label[idx - 1] | label[idx + 1] | label[idx - W] | label[idx + W];
                        int outline = edge ? 155 : 0;
                        r += outline;
                        g += outline;
                        b += outline;
                        a += outline + int(shadow[j] * (255 - outline));
                        continue;
                    }
                    a += 255;
                    double d = depth[idx];
                    if (id == 13) {
                        r += 190;
                        g += 67;
                        b += 55;
                        continue;
                    }
                    if (id == 12) {
                        V v = (V{double(2 * x + (k & 1)), double(2 * y + (k >> 1)), d} - screen(c.ball)) *
                              (1 / (R * 7.65 * c.toyScale));
                        double angle = c.ball.x / 7.65 + .47, xx = v.x * cos(angle) + v.y * sin(angle),
                               yy = v.y * cos(angle) - v.x * sin(angle);
                        // Three bundles of strands wrapped around the sphere in different directions.
                        double strand = xx * .85 - yy * .53 - .23 * v.z;
                        double band = xx * .58 + yy * .815 + .18 * v.z;
                        double cross = xx * .96 + yy * .29 - .22 * v.z;
                        double s = abs(strand) < .415 ? strand : abs(band) < .52 ? band : cross;
                        double fibers = .5 + .5 * cos(s * 23.2);
                        double rim = sm(.25, .9, v.z);
                        double l =
                            sat(.24 + .27 * rim + .24 * v.z - .24 * v.x - .35 * v.y + .38 * (fibers - .45));
                        r += int(128 + 125 * sm(0, .75, l));
                        g += int(31 + 118 * l);
                        b += int(40 + 84 * l);
                        continue;
                    }
                    if (id == 2) {
                        V v = (V{double(2 * x + (k & 1)), double(2 * y + (k >> 1)), d} - center) * (1 / R);
                        if (dot(v, F) > .59 * radius) {
                            double u = dot(v, X), high = dot(v, Y);
                            double ex = (abs(u - c.gaze * 1.2) - .422 * radius) * 1.12, ey = high + 2.55;
                            if (abs(ex) < 5.15 && abs(ey) < 5.3) {
                                double dist = len(ex, ey / (1 - .925 * lid));
                                double ring = sat((4.88 - dist) * 2.2) * sat((dist - 2.67) * 2.1);
                                if (lid < .34 && c.smile < .1 && sq(ex + 1.24) + sq(ey - 1.35) < .77) {
                                    r += 255;
                                    g += 242;
                                    b += 191;
                                    continue;
                                }
                                double arc = sat((1.1 - abs(ey - (1.4 - .115 * ex * ex))) * 2) *
                                             sat((4.5 - abs(ex)) * 2);
                                double shut = sat((1.05 - abs(ey + .53 - .062 * ex * ex)) * 2) *
                                              sat((4.35 - abs(ex)) * 2);
                                double gold = mix(mix(ring, shut, sm(.55, .97, lid)), arc, c.smile);
                                if (gold > .01) {
                                    r += int(255 * gold);
                                    g += int(194 * gold);
                                    b += int(46 * gold);
                                    continue;
                                }
                            }
                            if (mouth > .08 && abs(u) < 5 &&
                                sq(u / 4.45) + sq((high + 8.5) / ((4.1 + 1.2 * c.yawn) * mouth)) < 1) {
                                bool tongue = high < -8.8 - .08 * u * u;
                                if (abs(abs(u) - 2.7) < .68 && high > -6.65) {
                                    r += 233;
                                    g += 233;
                                    b += 223;
                                } else {
                                    r += tongue ? 248 : 143;
                                    g += tongue ? 112 : 34;
                                    b += tongue ? 117 : 45;
                                }
                                continue;
                            }
                        }
                    }
                    if (id != 1) {
                        float nearZ = min({depth[idx - 1], depth[idx + 1], depth[idx - W], depth[idx + W]});
                        if (nearZ > -9000) {
                            int shade = int(lim((d - nearZ) / R - 1.85, 0, 6) * (id == 2   ? 6.6
                                                                                 : id == 4 ? 4.6
                                                                                           : 3.7));
                            r += shade;
                            g += shade;
                            b += shade;
                        }
                    }
                }
                pixels[j] = {uint8_t((b + 2) / 4), uint8_t((g + 2) / 4), uint8_t((r + 2) / 4),
                             uint8_t((a + 2) / 4)};
            }
    }
};
