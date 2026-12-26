#include "paint.h"
#include "effects.h"
#include <cstdlib>
#define assert(x)                                                                                            \
    do {                                                                                                     \
        if (!(x)) {                                                                                          \
            printf("Failed at line %d: %s\n", __LINE__, #x);                                                 \
            std::exit(1);                                                                                    \
        }                                                                                                    \
    } while (false)
#include <cstdio>
#include <chrono>
int main(int argc, char **) {
    Cat c;
    Paint p;
    p.resize(1);
    for (int j = 0; j < 36; j++)
        for (int dist : {20, 45, 80, 250}) {
            c.reset(800, 600, 400, 300);
            c.pos = {400, 300 / P};
            V d = flat(j * tau / 36, dist);
            c.target(400 + d.x, 300 + d.y * P);
            c.wheel();
            V last = c.pos, orig = last;
            for (int i = 0; i < 129; i++) {
                if (i == 30)
                    c.target(20, 125);
                if (i == 49)
                    c.queue(Wave);
                c.wheel();
                c.tick(1. / 120);
                V step = c.pos - last;
                assert(dot(d, step) >= -1e-7 && abs(d.x * step.y - d.y * step.x) < .001);
                if (dist == 20)
                    assert((c.pos - orig).length() < .001);
                assert(std::isfinite(c.head.x) && c.act == Roll);
                last = c.pos;
            }
            c.advance(.04);
            assert(c.act == Wave);
        }
    for (int x : {0, 20, 240, 770, 799})
        for (int y : {0, 20, 300, 598}) {
            c.reset(800, 600, 400, 300);
            c.target(x, y);
            c.advance(.72);
            c.wheel();
            for (int i = 0; i < 1080; i++) {
                c.tick(1. / 60);
                assert(c.pos.x >= 34.99 && c.pos.y * P >= 83.99 && c.pos.x <= 765.01 &&
                       c.pos.y * P <= 582.01);
            }
            if (c.sleep <= .95)
                printf("x%d y%d idle=%.2f sleep %.2f toy=%.2f rest%d\n", x, y, c.t - c.last, c.sleep,
                       c.toyTime, c.rest);
            assert(c.sleep > .95);
            c.target(400, 300);
            c.advance(.2);
            assert(c.sleep < .08);
        }
    c.reset(640, 360, 420, 210);
    c.left(true);
    c.left(false);
    c.advance(.08);
    assert(c.act == Tap);
    c.left(true);
    c.left(false);
    c.advance(.08);
    assert(c.act == Joy);
    c.advance(1);
    c.left(true);
    c.target(350, 244);
    c.advance(.5);
    c.left(false);
    c.advance(.1);
    assert(c.act == Jump);
    c.advance(1);
    c.rightHeld = true;
    c.queue(Wave);
    c.advance(2);
    assert(c.act == Wave);
    c.rightHeld = false;
    c.advance(.6);
    assert(!c.act);
    c.queue(Hop);
    c.advance(.24);
    assert(c.lift > 10);
    c.advance(.6);
    c.wheel();
    c.advance(1.4);
    c.wheel();
    assert(!c.pending);
    c.advance(1.3);
    c.wheel();
    assert(c.pending == Roll);
    c.reset(640, 360, 420, 210);
    c.advance(4.5);
    assert(c.play > .98 && c.toyScale > .9);
    c.target(180, 170);
    c.advance(.2);
    assert(c.toyScale < .01 && c.speed > 0);
    c.reset(640, 360, 420, 210);
    c.toyTurn = false;
    c.advance(6.95);
    assert(c.yawn > .9 && c.sleep < .01);
    c.advance(2.6);
    assert(c.sleep > .95);
    c.playNow();
    c.advance(1.45);
    assert(c.toyScale > .96 && c.sleep < .01);
    c.advance(4.7);
    assert(c.play < .01 && c.toyScale < .01);
    for (int i = 0; i < 13; i++)
        for (int j = 0; j < 13; j++) {
            PointerMotion m;
            m.change(i, 0);
            m.change(j, .2);
            Raster img;
            img.reset(60, 60);
            img.glyph(m.current(.275));
            int opaque = 0;
            for (auto px : img.pixels) {
                assert(px.a >= px.r && px.a >= px.g && px.a >= px.b);
                if (px.a > 100)
                    opaque++;
            }
            assert(opaque > 5);
            auto before = m.current(.265);
            m.change((i + j + 3) % 13, .265);
            auto after = m.current(.265);
            for (int k = 0; k < 18; k++)
                assert(abs(before[k].x - after[k].x) < .001);
        }
    PointerMotion click;
    click.change(0, 0);
    click.press(.1);
    assert(click.current(.209)[0].r > 7 && abs(click.current(.55)[0].r - 4.1) < .01);
    for (int j = 0; j < 100; j++) {
        double at = .1 + j * .005;
        PointerMotion quick = click;
        double gain = quick.gain(at), squash = quick.squash(at);
        quick.press(at);
        assert(abs(gain - quick.gain(at)) < .001 && abs(squash - quick.squash(at)) < .001);
    }
    printf("169 cursor pairs, interrupted transitions, click, toy and cancellation passed.\n");
    printf("144 rolls, 20 boundaries, input gestures, cooldown, yawn, sleep and wake passed.\n");
    c.reset(640, 360, 420, 210);
    auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < 600; i++) {
        c.target(320 + 200 * cos(i * .035), 180 + 93 * sin(i * .035));
        c.advance(1. / 60);
        p.render(c);
    }
    printf("motion and raster %.3f ms/frame\n",
           std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / 600);
    if (argc < 2)
        return 0;
    FILE *f = nullptr;
    fopen_s(&f, "../render/demo.bin", "wb");
    assert(f);
    p.resize(2);
    c.reset(520, 256, 390, 156);
    PointerMotion fx;
    fx.change(0, 0);
    FILE *overlays = nullptr;
    fopen_s(&overlays, "../render/ink.bin", "wb");
    assert(overlays);
    Raster img;
    for (int i = 0; i < 60 * 20; i++) {
        double t = i / 60.;
        if (i < 90)
            c.target(390 - 275 * sm(.2, 1.4, t), 156 + 33 * sin(t * 4));
        if (i == 90) {
            c.target(348, 202);
            c.wheel();
        }
        if (i == 188)
            c.queue(Wave);
        if (i == 247)
            c.queue(Hop);
        if (i == 289)
            c.queue(Tap);
        if (i == 326)
            c.wheel();
        if (i == 326 + 85)
            c.playNow();
        if (i == 1135)
            c.target(122, 123);
        if (i == 1180)
            c.target(380, 194);
        c.advance(1. / 60);
        p.render(c);
        int coords[] = {int(c.pos.x * 2) - p.w / 2, int(c.pos.y * P * 2) - 232, int(c.mouse.x * 2),
                        int(c.mouse.y * P * 2)};
        fwrite(coords, sizeof(coords), 1, f);
        fwrite(p.pixels.data(), 4, p.pixels.size(), f);
        if (i == 28 || i == 73 || i == 119 || i == 191)
            fx.press(t);
        if (i == 53)
            fx.change(9, t);
        if (i == 93)
            fx.change(3, t);
        if (i == 151)
            fx.change(1, t);
        if (i == 288)
            fx.change(0, t);
        img.reset(120, 120, 2);
        img.pointer(fx, t);
        fwrite(img.pixels.data(), 4, img.pixels.size(), overlays);
        if (i < 320) {
            double strength = sm(198, 207.3, i) * (1 - sm(270, 284.1, i));
            for (int j = 0; j < 2; j++) {
                img.reset(120, 120, 2);
                img.bracket(j ? 1 : -1, strength, 14.8);
                fwrite(img.pixels.data(), 4, img.pixels.size(), overlays);
            }
            img.reset(336, 8, 2);
            img.sweep(sat((i - 252) / 30.), false);
            fwrite(img.pixels.data(), 4, img.pixels.size(), overlays);
        }
    }
    fclose(overlays);
    fclose(f);
}
