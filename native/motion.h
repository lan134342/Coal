#pragma once
#include <algorithm>
#include <cmath>
using std::abs;
using std::max;
using std::min;
constexpr double PI = 3.141592653589793, tau = PI * 2, P = .46875, C = .88333087657;
inline double sq(double a) {
    return a * a;
}
inline double len(double x, double y) {
    return sqrt(x * x + y * y);
}
inline double lim(double v, double a, double b) {
    return min(b, max(a, v));
}
inline double sat(double v) {
    return lim(v, 0, 1);
}
inline double mix(double a, double b, double u) {
    return a + (b - a) * u;
}
inline double ease(double v) {
    v = sat(v);
    return v * v * (3 - 2 * v);
}
inline double sm(double a, double b, double v) {
    return ease((v - a) / (b - a));
}
inline double fade(double a, double b, double k, double dt) {
    return mix(a, b, 1 - exp(-k * dt));
}
inline double turn(double a, double b) {
    return remainder(b - a, tau);
}
inline double follow(double a, double b, double k, double dt, double cap = 30) {
    return a + lim(turn(a, b) * (1 - exp(-k * dt)), -cap * dt, cap * dt);
}
struct V {
    double x = 0, y = 0, z = 0;
    V operator+(V b) const { return {x + b.x, y + b.y, z + b.z}; }
    V operator-(V b) const { return {x - b.x, y - b.y, z - b.z}; }
    V operator*(double k) const { return {x * k, y * k, z * k}; }
    double length() const { return sqrt(x * x + y * y + z * z); }
    double angle(double fallback) const { return abs(x) + abs(y) < .05 ? fallback : atan2(y, x); }
    V project() const { return {x, P * y - C * z, C * y + P * z}; }
};
inline V mix(V a, V b, double u) {
    return a + (b - a) * u;
}
inline V cross(V a, V b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline double dot(V a, V b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
inline V flat(double a, double x = 1, double y = 0, double z = 0) {
    return {x * cos(a) - y * sin(a), x * sin(a) + y * cos(a), z};
}
inline V perp(double a) {
    return flat(a, 0, 1);
}
constexpr V Z{0, 0, 1};
struct Leg {
    V root, knee, wrist, foot, anchor, slip;
    double height = 0, load = 0;
    bool locked = false;
};
enum Action { None, Tap, Joy, Jump, Roll, Wave, Hop };
struct Cat {
    // Ground is in model units. The y axis is foreshortened only at projection.
    V pos, mouse, vel, restPoint, press, click, queuedAt;
    double w = 1920, h = 1080, t = 0, last = 0, pressTime = 0, clickTime = -10, scrollTime = -10,
           rollTime = -10, notice = -10;
    bool rest = true, held = false, drag = false, rightHeld = false;
    int edge = 0;
    Action pending = None, act = None;
    double start = 0, elapsed = 0, paw = 1, side = 1;
    V origin, travelDelta, rollDir{1, 0, 0};
    double yaw = 2.1, neck = 2.1, pelvis = 2.1, tail = 2.1, tip = 2.1, omega = 0, bank = 0, look = 2.1,
           travel = 2.1, speed = 0, drive = 0, run = 0, stride = 0, phase = 0, brake = 0, focus = 0,
           sleep = 0, gaze = 0, beat = 0, squat = 0, wait = 0, reach = 0, lift = 0, tap = 0, stretch = 0,
           smile = 0, curl = 0, barrel = 0, tailSide = -1, back = 0, unroll = 0, rolling = 0, wave = 0,
           swing = 0, hop = 0, ear = 0, yawn = 0, arch = 0, wake = 0, breath = 0, chestYaw = 0;
    V head, chest, hip, belly, face, across, up;
    double play = 0, toyTime = 0, toyScale = 0, sleepy = 0, nest = 0, lean = 0, playStart = -100,
           lastGame = -100;
    bool chose = false, toyTurn = true;
    V ball;
    void playNow() {
        act = pending = None;
        held = drag = rightHeld = false;
        rest = true;
        restPoint = mouse;
        vel = {};
        last = t;
        chose = true;
        playStart = t + .12;
        lastGame = t;
    }
    void idlePose(double idle, double dt) {
        if (idle <= 0) {
            chose = false;
            playStart = -100;
        } else if (!chose && idle > 3.0) {
            chose = true;
            if (toyTurn && t - lastGame > 14) {
                playStart = t;
                lastGame = t;
            }
            toyTurn = !toyTurn;
        }
        const bool playing = playStart >= 0;
        if (playing)
            toyTime = max(0., t - playStart);
        double u = toyTime;
        double game = playing ? sm(0, .48, u) * (1 - sm(3.94, 4.56, u)) : 0;
        play = fade(play, game, playing ? 28 : 33, dt);
        if (play < .0001)
            play = 0;
        double out = sm(.38, .95, u) * (1 - sm(3.58, 4.12, u));
        toyScale = out * sm(0, .48, play);
        // The paws meet the ball on alternating sides. Its first hop loses energy on each pass.
        double k = lim((u - .91) / .68, 0, 4), f = k - floor(k);
        double bounce = 4 * f * (1 - f) * max(0., 1 - k * .22);
        double x = -21 * cos(PI * k);
        double space = lim((h - pos.y * P - 2) / P, 16, 34);
        ball = {mix(-6., x, out), mix(9., space, out), 7.65 * toyScale + 4.4 * bounce};
        lean = play * ball.x / 21.;
        if (playing)
            idle = max(0., u - 1.8);
        // Keep the head facing forward across the end of the yawn, then lower the
        // shoulders before the chin. Avoid reopening the eyes between poses.
        double prepare = sm(5.52, 6.6, idle);
        double bed = sm(7.22, 9.13, idle);
        yawn = fade(yawn, sm(5.97, 6.72, idle) * (1 - sm(7.02, 7.95, idle)), idle ? 18 : 26, dt);
        arch = fade(arch, sm(5.65, 6.78, idle) * (1 - sm(7.02, 8.32, idle)), 15, dt);
        sleepy = fade(sleepy, prepare, 16, dt);
        nest = fade(nest, sm(6.84, 8.68, idle), idle ? 15 : 20, dt);
        if (sleep > .85 && !idle)
            wake = 1;
        wake = fade(wake, 0, 5, dt);
        sleep = fade(sleep, bed, idle ? 14 : 19, dt);
        if (sleep < .001)
            sleep = 0;
    }
    Leg legs[4];
    V aim() const {
        return {lim(mouse.x + edge * 36 * (1 - sm(65, 98, mouse.y * P)), 37, w - 37),
                lim(mouse.y - 9 / P, 85 / P, (h - 19) / P)};
    }
    void reset(double width, double height, double x, double y) {
        *this = Cat{};
        w = width;
        h = height;
        target(x, y);
        rest = true;
        restPoint = mouse;
        pos = aim();
        pos.x = lim(pos.x + (x < w - 85 ? 24 : -24), 38, w - 38);
        yaw = neck = pelvis = tail = tip = look = travel = atan2(max(13., mouse.y - pos.y), x - pos.x);
        skeleton(.01);
    }
    void target(double x, double y) {
        V m{x, y / P};
        if (mouse.x == x && mouse.y == m.y)
            return;
        mouse = m;
        if (y > 98)
            edge = 0;
        else if (x < 73)
            edge = 1;
        else if (x > w - 73)
            edge = -1;
        else if (!edge)
            edge = pos.x >= x ? 1 : -1;
        if (len(x - restPoint.x, y - restPoint.y * P) > 8.2) {
            rest = false;
            restPoint = mouse;
            last = t;
        }
        if (held && (mouse - press).length() > 6)
            drag = true;
        if ((pending == Tap || pending == Jump) && (mouse - queuedAt).length() > 60)
            pending = None;
    }
    void queue(Action kind) {
        last = notice = t;
        if (kind != Tap)
            clickTime = -10;
        if (kind == Joy && act == Tap)
            act = None;
        pending = kind;
        queuedAt = mouse;
        if (kind == Jump)
            rest = false;
    }
    void left(bool down) {
        if (down) {
            held = true;
            pressTime = last = t;
            press = mouse;
            drag = false;
        } else if (held) {
            held = false;
            if (drag)
                queue(Jump);
            else if (t - clickTime < .4 && (mouse - click).length() < 21)
                queue(Joy);
            else {
                queue(Tap);
                clickTime = t;
                click = mouse;
            }
            drag = false;
        }
    }
    void wheel() {
        bool burst = t - scrollTime < .32;
        scrollTime = t;
        if (burst || held || act || pending || t - rollTime < 2.4)
            return;
        rollTime = t;
        queue(Roll);
    }
    void begin() {
        act = pending;
        pending = None;
        start = t;
        elapsed = 0;
        origin = pos;
        V d = aim() - pos;
        double dist = d.length();
        paw = turn(yaw, look) > 0 ? 1 : -1;
        if (act == Wave)
            paw = mouse.x < pos.x ? 1 : -1;
        if (act == Roll) {
            // Lock direction and distance once. A moving pointer cannot steer a mid-air roll.
            V raw = mouse - pos;
            rollDir = raw.length() > 1 ? raw * (1 / raw.length()) : V{1, 0, 0};
            side = rollDir.x < 0 ? -1 : 1;
            double span = min(124., max(0., raw.length() - 29)) * sm(42, 76, raw.length());
            if (raw.length() < 44) {
                span = 0;
                rollDir = {side, 0, 0};
            }
            auto limit = [&](double x, double dx, double lo, double hi) {
                if (abs(dx) > .0001)
                    span = min(span, max(0., ((dx > 0 ? hi : lo) - x) / dx));
            };
            limit(pos.x, rollDir.x, 36, w - 36);
            limit(pos.y, rollDir.y, 84 / P, (h - 18) / P);
            travelDelta = rollDir * span;
        } else
            travelDelta = d * sat(1 - 16 / max(1., dist));
        if (act == Roll || act == Jump) {
            rest = false;
            vel = {};
        }
    }
    void action(double dt) {
        tap = lift = stretch = smile = curl = barrel = squat = unroll = rolling = wave = swing = hop = 0;
        ear = sin(PI * sat((t - notice) / .235));
        if (!act)
            return;
        if (!(act == Wave && rightHeld && elapsed > .38))
            elapsed += dt;
        constexpr double duration[] = {1, .41, .88, .53, 1.08, .82, .55};
        double u = sat(elapsed / duration[act]);
        switch (act) {
        case Tap:
            tap = sm(0, .33, u) * (1 - sm(.5, 1, u));
            squat = 2.5 * sin(u * PI);
            reach = sm(.18, .48, u) * (1 - sm(.60, 1, u));
            break;
        case Joy:
            smile = sm(.05, .22, u) * (1 - sm(.77, 1, u));
            squat = -3 * smile * (.7 - .3 * cos(4 * PI * u));
            break;
        case Wave:
            wave = sm(0, .24, u) * (1 - sm(.65, .99, u));
            swing = sin((t - start) * 17 - .65) * wave;
            squat = -2.7 * wave;
            break;
        case Hop: {
            double f = sat((u - .19) / .57);
            hop = sin(f * PI);
            squat = 6 * sq(sin(PI * sat(u / .22))) + 4.6 * sq(sin(PI * sat((u - .74) / .26)));
            lift = 4 * f * (1 - f) * lim(pos.y * P - 65, 13, 25);
            smile = hop * .92;
            break;
        }
        case Jump: {
            double p = sat((u - .2) / .62);
            pos = origin + travelDelta * ease(p);
            lift = 4 * p * (1 - p) * (14 + min(9., travelDelta.length() * .074));
            stretch = sin(PI * p);
            squat = 5 * sin(PI * sat(u / .23)) + 4 * sin(PI * sat((u - .8) / .2));
            break;
        }
        case Roll: {
            double brace = sq(sin(PI * sat(u / .255))), settle = sq(sin(PI * sat((u - .76) / .24)));
            rolling = sm(.135, .824, u);
            unroll = sm(.685, .965, u);
            curl = sm(.05, .25, u) * (1 - sm(.73, .98, u));
            barrel = tau * rolling - .088 * brace + .112 * settle;
            squat = 6 * brace + 4.5 * settle;
            pos = origin + travelDelta * rolling;
            break;
        }
        default:
            break;
        }
        if (u >= 1) {
            act = None;
            last = t;
            barrel = 0;
        }
    }
    void tick(double dt) {
        t += dt;
        if (held) {
            if (t - pressTime > .23)
                drag = true;
            last = t;
        }
        double gap = drag ? 79 : pending == Jump ? 16 : 22;
        if (!act && pending && sleep < .18 &&
            (rest || (aim() - pos).length() < (pending == Jump ? 160 : 43) ||
             (pending != Tap && pending != Jump)))
            begin();
        action(dt);
        V delta = aim() - pos, toMouse = mouse - pos;
        double d = delta.length();
        bool blocked = act == Jump || act == Roll, waiting = drag && d <= gap + 6;
        if (!rest && !blocked && !drag && d < gap + 3.6 && speed < 40 &&
            (t - last > .4 || (d < gap + .5 && speed < 3))) {
            rest = true;
            restPoint = mouse;
            last = t;
        }
        bool planted = rest || waiting;
        double idle = rest && !act && !held && !pending ? t - last : 0;
        idlePose(idle, dt);
        double direct = delta.angle(travel);
        V towards = (rest ? restPoint : mouse) - pos;
        towards.y = max(13., towards.y);
        double idleDir = towards.angle(neck);
        if (!planted && !blocked && d > gap + 2)
            travel = direct;
        double goal = planted ? idleDir : travel;
        if (act == Roll)
            goal = PI / 2 + turn(PI / 2, d > gap + 2 ? direct : idleDir) * unroll;
        else if (blocked)
            goal = travelDelta.angle(travel);
        goal += turn(goal, PI * .5 + .23 * nest) * sleepy;
        goal += turn(goal, PI * .5 - .13 * lean) * play;
        double display = max(wave, smile) * (1 - sm(42, 160, d));
        goal += turn(goal, PI / 2) * display * .8;
        double steer = turn(yaw, goal);
        if (abs(steer) > 2.8 && abs(omega) > 2 && steer * omega < 0)
            steer = copysign(tau - abs(steer), omega);
        omega = fade(omega, lim(steer * (planted ? 10.5 : 16.8), -16.2, 16.2), planted ? 24 : 32, dt);
        if (abs(omega) < .008 && abs(steer) < .001)
            omega = 0;
        yaw = turn(0, yaw + omega * dt);
        pelvis = yaw + lim(turn(yaw, follow(pelvis, yaw, 15, dt)), -.69, .69);
        tail = follow(tail, pelvis, 13, dt);
        tip = follow(tip, tail, 9, dt);
        double rear = -sin(pelvis);
        if (rear < .48)
            tailSide = cos(pelvis) > 0 ? 1 : -1;
        back = fade(back, tailSide * sm(.58, .98, rear), 14, dt);
        double av = abs(turn(yaw, travel)), error = max(0., d - gap);
        double v = blocked || planted
                       ? 0
                       : min({480., error * 8.5, sqrt(1910 * error)}) * (1 - .85 * sm(.38, 2.65, av));
        double before = vel.length();
        vel = mix(vel, flat(direct, v), 1 - exp(-(error < 38 ? 26 : before > v + 40 ? 21 : 15) * dt));
        if (!blocked) {
            pos = pos + vel * dt;
            pos.x = lim(pos.x, 35, w - 35);
            pos.y = lim(pos.y, 84 / P, (h - 18) / P);
        }
        if (planted && vel.length() < 1)
            vel = {};
        speed = vel.length();
        double squeeze = sat((before - speed) / max(.001, dt * 3600));
        brake = fade(brake, squeeze, squeeze > brake ? 26 : 8, dt);
        bank = fade(bank, lim(omega * .064, -.5, .5) * sm(18, 275, speed), 13, dt);
        if (planted)
            toMouse.y = max(8., toMouse.y);
        look = blocked ? goal : toMouse.angle(planted ? idleDir : travel);
        look += turn(look, goal) * sleepy;
        look += turn(look, PI * .5 - .67 * lean) * play;
        look += turn(look, PI / 2) * display;
        double rel = turn(yaw, look);
        if (abs(rel) > 2.65 && abs(steer) > 1.9)
            rel = copysign(abs(rel), steer);
        neck = follow(neck, yaw + lim(rel, -1.09, 1.09), planted && abs(steer) < .15 ? 12 : 31, dt, 20);
        neck = yaw + lim(turn(yaw, neck), -1.13, 1.13);
        gaze = fade(gaze, lim(turn(neck, look), -.75, .75), 23, dt);
        focus = fade(focus, 1 - sm(24, 117, toMouse.length()), 14, dt);
        double ground = blocked ? 0 : len(speed, 13 * omega), pitch = lim(17 + speed * .36, 22, 191);
        phase = fmod(phase + dt * lim(ground / pitch, 0, 3.08), 1);
        stride = fade(stride, min(16., pitch * .25) * sm(0, 25, ground), 20, dt);
        drive = fade(drive, sm(1.3, 24, ground), ground < 4 ? 14 : 26, dt);
        run = fade(run, sm(132, 340, speed), 15, dt);
        beat = tau * phase;
        if (speed < .1 && drive < .001)
            drive = 0;
        wait = fade(wait, waiting ? 1 : 0, 14, dt);
        skeleton(dt);
    }
    void advance(double dt) {
        int n = max(1, int(ceil(dt * 120 - .00001)));
        for (int i = 0; i < n; i++)
            tick(dt / n);
    }
    static double cycle(const double *v, double p) {
        double k = (p + 1) * 8;
        int i = int(k);
        double u = k - i;
        double a = v[(i - 1) & 7], b = v[i & 7], c = v[(i + 1) & 7], d = v[(i + 2) & 7];
        return b + .5 * u * ((c - a) + u * (2 * a - 5 * b + 4 * c - d + u * (3 * (b - c) + d - a)));
    }
    void skeleton(double dt);
    V spin(V p) const {
        if (!barrel)
            return p;
        double a = dot(p, rollDir), c = cos(barrel), s = sin(barrel);
        return p + rollDir * (a * (c - 1) + p.z * s) + Z * (p.z * (c - 1) - a * s);
    }
};

inline void Cat::skeleton(double dt) {
    // Periodic cubic interpolation of the eight poses sampled for the web prototype.
    constexpr double front[] = {3, 11.8, 16, 13, 2.3, -9.2, -12, -5},
                     hind[] = {-3, -11.8, -15.3, -9, 2.2, 10.6, 13, 6},
                     foreLift[] = {6.5, 7, 4.5, .25, 0, .6, 6.5, 8.8},
                     rearLift[] = {0, 1.3, 5.8, 8, 6.5, 3.7, .5, 0},
                     spine[] = {1.8, 2.2, 2, .25, -.6, 1.25, 2.8, 2.6},
                     nod[] = {1.4, 2.8, 3.1, 1.5, -1.8, -3.7, -4.1, -1.8},
                     extension[] = {-.21, .65, 1, .76, .21, -.66, -1, -.8};
    double tuck = max(curl, sleep);
    breath = mix(sin(t * 3.5) * .68, sin(t * 2.6) * 1.12, sleep) * (1 - drive);
    double stretchBack = cycle(extension, phase) * run;
    double bounce = mix(-cos(2 * beat) * 1.6 * drive, cycle(spine, phase), run);
    double sway = sin(beat) * drive * (1 - run), lower = squat + 3.7 * wait + 4 * brake;
    chestYaw = yaw + bank * .32;
    double chestZ = 24.5 + bounce + breath - lower + lift - 3.4 * arch - 4.5 * play - 4 * nest;
    chest =
        flat(chestYaw, 11.8 + stretchBack * 3.6 + stretch * 3.8 + arch * 2, sway * 1.3 + bank * 3.7, chestZ);
    hip = flat(pelvis, -11.8 - stretchBack * 3.7 - stretch * 3.8, -sway - bank * 2.8,
               23.4 + bounce + breath * .35 + 1.2 * run - lower * .2 + lift + 4 * arch);
    double hZ = mix(47.2 + breath + sway * .88 + bounce * .62, 42.3 + cycle(nod, phase), run) - focus * 2.1 +
                3.2 * sin(neck) - 4 * stretch - 1.18 * lower + lift + 3 * yawn + 4 * wake - 6.2 * play -
                5.2 * nest;
    head = chest + flat(neck, 6.75 + 1.6 * run + stretch * 3, bank * 5.3 - wave * paw * 3.6, hZ - chestZ);
    double arc = sin(tau * rolling), invert = .5 - .5 * cos(tau * rolling), reply = pending ? ear * curl : 0;
    chest = mix(mix(chest, {side * 1.4, 5, 21.5}, curl), {-5, 1, 14 + breath * .7}, sleep);
    hip = mix(mix(hip, {-side * 2.4, -9, 22.5}, curl), {7, -4, 13 + breath * .7}, nest);
    belly = mix(chest, hip, .52) + Z * ((-.85 - 1.65 * stretchBack) * (1 - tuck));
    head = mix(mix(head, {side * (1.7 + 2.6 * arc), 12.5, 26.7 - 3.8 * invert}, curl),
               {-5, 8, 17.6 + breath * .95}, sm(.02, 1, sleep));
    double a = neck + turn(neck, PI * .5 + side * (.1 - .27 * arc)) * curl;
    a += turn(a, PI * .4) * sleep;
    double pitch =
        mix(.135 - .108 * focus + .032 * run * cos(beat) + .022 * breath - .14 * brake + .18 * sleep -
                .21 * sm(.08, .91, -sin(a)) + .16 * wave + .51 * yawn + .15 * wake - .19 * play,
            .215 - .36 * invert + .16 * reply, curl);
    double tilt = -bank * .71 + .042 * sway + .045 * breath + .28 * sleep + .15 * smile + .36 * wave * paw +
                  .1 * swing + side * curl * .20 * arc - .11 * yawn - .14 * lean;
    face = flat(a, cos(pitch), 0, sin(pitch));
    V right = perp(a);
    across = right * cos(tilt) + cross(face, right) * sin(tilt);
    up = cross(face, across);
    for (int i = 0; i < 4; i++) {
        Leg &l = legs[i];
        bool fore = i < 2;
        double sign = i % 2 ? 1 : -1, bearing = fore ? chestYaw : pelvis;
        V root = fore ? chest : hip;
        double gait = fmod(phase + (fore ? 0 : .51) + (sign < 0 ? .5 : 0), 1),
               flight = sat((gait - .56) / .44);
        double step = stride * (gait < .56 ? 1 - 2 * gait / .56 : -cos(flight * PI));
        double dist = mix(step, cycle(fore ? front : hind, phase + sign * .036), run);
        double raised = drive * (fore ? 9.4 : 8.2) * pow(max(0., sin(PI * flight)), 1.4);
        double z = mix(raised, max(0., cycle(fore ? foreLift : rearLift, phase + sign * .036)), run) + lift;
        V top = root + perp(bearing) * (sign * (fore ? 6.4 : 6.15));
        double offset = (fore ? 1.6 : -1.35) + dist + (fore ? 13 : -10) * stretch + (fore ? 4 : -3) * brake +
                        (fore ? 13 : -3) * arch;
        V foot = root + flat(bearing, offset, sign * (8.6 + raised * .105 + abs(bank) * 4) - bank * 6,
                             5.3 + z - root.z);
        if (fore && sign == paw && tap) {
            V dir = mouse - pos;
            dir = dir * min(1., 33 / max(1., dir.length()));
            foot = mix(foot, mix(flat(neck, 19, sign * 10), dir, reach), tap);
            z += tap * (19 * (1 - reach) + .7);
            foot.z = 5.3 + z;
        }
        if (fore && wave && sign == paw) {
            foot = mix(foot,
                       chest + flat(bearing, 7 + 4 * swing, sign * (26.3 + 3.2 * swing), 7.8 - 4.8 * swing),
                       wave);
            z = max(0., foot.z - 5.3);
        }
        if (hop) {
            foot = mix(foot, root + flat(bearing, 0, sign * (fore ? 19.2 : 8.4), fore ? 1.5 : -12), hop);
            z = max(0., foot.z - 5.3);
        }
        if (fore && play > .001) {
            // Positive local side is screen-left when the cat faces the viewer.
            double sideX = -sign;
            double liftPaw = 0, push = 0;
            for (int j = 0; j <= 4; j++)
                if ((j % 2 == 0) == (sign > 0)) {
                    double dtHit = toyTime - (.91 + j * .68);
                    liftPaw = max(liftPaw, sm(-.29, -.06, dtHit) * (1 - sm(.055, .29, dtHit)));
                    push = max(push, sm(-.06, .13, dtHit) * (1 - sm(.14, .29, dtHit)));
                }
            V meet{sideX * (26.4 - 7 * push), ball.y - 4, 8.3};
            V reachBall = mix({sideX * 10.5, 15, 5.3}, meet, liftPaw);
            reachBall.z += sin(PI * liftPaw) * 6;
            foot = mix(foot, reachBall, play);
            z = max(0., foot.z - 5.3);
        }
        // Plant the supporting paw in world space; release it as the stride lifts.
        V world = pos + foot;
        world.z = 0;
        double load = (1 - sm(.1, 3.4, z)) * (1 - tuck);
        if (load > .8 && !l.locked) {
            l.locked = true;
            l.anchor = world;
        }
        if (load < .08)
            l.locked = false;
        V diff = l.anchor - world;
        double err = diff.length();
        if (err > 12)
            l.anchor = world;
        l.slip = mix(l.slip, diff * (l.locked ? load * (1 - sm(3.5, 12, err)) * drive : 0),
                     1 - exp(-(l.locked ? 35 : 28) * dt));
        foot = foot + l.slip;
        double flex = lim(1 - len(top.x - foot.x, top.y - foot.y) / 24, .15, 1);
        V knee = mix(top, foot, .46) + flat(bearing, (fore ? -1 : 1) * (2.8 + min(9., z) * .4) * flex);
        V wrist = mix(top, foot, .81) + flat(bearing, fore ? -1.2 : -3.25 * flex);
        if (fore && sign == paw)
            knee.z -= 5 * wave;
        double flick = reply * (pending == Hop || sign == side ? 1 : 0);
        V tucked = fore ? V{-sign * (13.4 + 1.65 * arc + 5.3 * flick), 18.2 + 4 * flick,
                            10.5 - side * sign * 2.1 * arc + 2 * invert + 3 * flick}
                        : V{-sign * 11.3, -6, 10.8};
        V folded = mix(tucked, {sign * 7, fore ? 7. : -4., 6}, sleep);
        l.root = top;
        l.height = z;
        l.load = load;
        l.knee = mix(knee, mix(top, folded, .6), tuck);
        l.wrist = mix(wrist, mix(top, folded, .81), tuck);
        l.foot = mix(mix(foot, tucked, curl), {sign * 7, fore ? 7. : -4., 6}, sleep);
    }
}
