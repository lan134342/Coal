#pragma once
#include "effects.h"
#include "selection.h"
static LRESULT CALLBACK effectProc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    if (msg == WM_NCHITTEST)
        return HTTRANSPARENT;
    if (msg == WM_MOUSEACTIVATE)
        return MA_NOACTIVATE;
    if (msg == WM_CLOSE)
        return 0;
    return DefWindowProcW(h, msg, w, l);
}
struct Surface {
    HWND window = nullptr;
    HDC dc = nullptr;
    HBITMAP bitmap = nullptr;
    HGDIOBJ saved = nullptr;
    void *bits = nullptr;
    bool visible = false;
    Raster raster;
    bool allocate(int w, int h, double scale) {
        if (!window) {
            window = CreateWindowExW(
                WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TOPMOST,
                L"Coal.Ink.2", nullptr, WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, instance, nullptr);
            if (!window)
                return false;
        }
        if (!dc)
            dc = CreateCompatibleDC(nullptr);
        if (!dc)
            return false;
        if (!bitmap || raster.w != w || raster.h != h) {
            if (bitmap) {
                SelectObject(dc, saved);
                DeleteObject(bitmap);
                bitmap = nullptr;
            }
            BITMAPINFO ini{};
            auto &b = ini.bmiHeader;
            b.biSize = sizeof(b);
            b.biPlanes = 1;
            b.biWidth = w;
            b.biHeight = -h;
            b.biBitCount = 32;
            b.biCompression = BI_RGB;
            bitmap = CreateDIBSection(dc, &ini, DIB_RGB_COLORS, &bits, nullptr, 0);
            if (!bitmap)
                return false;
            saved = SelectObject(dc, bitmap);
        }
        raster.reset(w, h, scale);
        return true;
    }
    bool square(double s) {
        int size = 2 * int(ceil(30 * s));
        return allocate(size, size, s);
    }
    bool show(POINT center, bool hidden = false) {
        if (!bitmap || !bits)
            return false;
        memcpy(bits, raster.pixels.data(), raster.pixels.size() * 4);
        POINT dst{center.x - raster.w / 2, center.y - raster.h / 2}, src{};
        SIZE size{raster.w, raster.h};
        BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
        if (!UpdateLayeredWindow(window, nullptr, &dst, &size, dc, &src, 0, &blend, ULW_ALPHA))
            return false;
        if (!visible && !hidden) {
            if (!SetWindowPos(window, HWND_TOPMOST, 0, 0, 0, 0,
                              SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW))
                return false;
            visible = true;
        }
        return true;
    }
    void hide() {
        if (window && visible)
            ShowWindow(window, SW_HIDE);
        visible = false;
    }
    ~Surface() {
        if (window)
            DestroyWindow(window);
        if (bitmap) {
            SelectObject(dc, saved);
            DeleteObject(bitmap);
        }
        if (dc)
            DeleteDC(dc);
    }
};
struct Effects {
    bool basic = true, selection = true, down = false, drag = false, word = false, reverse = false;
    bool dirty = true, failed = false, probing = false, finalNeeded = false;
    double start = -5, lastTap = -5, released = -5, sweepAt = -5, scale = 1, next = 0, lastFrame = -5,
           queryAt = -5;
    unsigned generation = 0, jobNumber = 0;
    POINT anchor{}, end{}, prior{}, painted{-50000, -50000}, sampled{};
    HCURSOR roles[13]{};
    Surface cursor, first, last, lines[12];
    PointerMotion motion;
    std::shared_ptr<SelectionQuery> job;
    std::array<RECT, 12> rects{};
    SelectionPose pose;
    HWND selectedWindow = nullptr;
    int count = 0;
    void rememberRoles() {
        for (int i = 0; i < 13; i++)
            roles[i] = LoadCursorW(nullptr, MAKEINTRESOURCEW(Pointers::ids[i]));
    }
    int role(CURSORINFO &info) const {
        info.cbSize = sizeof(info);
        if (!GetCursorInfo(&info) || info.flags != CURSOR_SHOWING || !info.hCursor)
            return -2;
        for (int i = 0; i < 13; i++)
            if (info.hCursor == roles[i])
                return i;
        return -1;
    }
    void clearSelection(double fadeAt = -1) {
        generation++;
        down = drag = word = probing = finalNeeded = false;
        released = lastTap = -5;
        count = 0;
        selectedWindow = nullptr;
        queryAt = -5;
        if (fadeAt >= 0 && pose.visible) {
            if (pose.leave < 0 || pose.leave > fadeAt)
                pose.leave = fadeAt;
        } else {
            pose = {};
            first.hide();
            last.hide();
        }
        for (auto &line : lines)
            line.hide();
    }
    void reset() {
        clearSelection();
        cursor.hide();
        motion = {};
        dirty = true;
        next = 0;
    }
    void button(USHORT flags, double clock) {
        POINT p{};
        if (!GetCursorPos(&p))
            return;
        if (flags & (RI_MOUSE_LEFT_BUTTON_DOWN | RI_MOUSE_RIGHT_BUTTON_DOWN | RI_MOUSE_MIDDLE_BUTTON_DOWN |
                     RI_MOUSE_BUTTON_4_DOWN | RI_MOUSE_BUTTON_5_DOWN)) {
            if (basic)
                motion.press(clock);
            if (selection) {
                bool twice = clock - lastTap <= GetDoubleClickTime() * .001 &&
                             abs(p.x - prior.x) <= GetSystemMetrics(SM_CXDOUBLECLK) &&
                             abs(p.y - prior.y) <= GetSystemMetrics(SM_CYDOUBLECLK);
                clearSelection(clock);
                if (flags & RI_MOUSE_LEFT_BUTTON_DOWN) {
                    CURSORINFO ci{};
                    probing = role(ci) == 1;
                    down = true;
                    word = twice;
                    anchor = end = p;
                    start = clock;
                    prior = p;
                    lastTap = clock;
                }
            }
            dirty = true;
            next = 0;
        }
        if (selection && down && (flags & RI_MOUSE_LEFT_BUTTON_UP)) {
            end = p;
            drag = drag || len(p.x - anchor.x, p.y - anchor.y) > 3 * scale;
            reverse = abs(end.y - anchor.y) > 10 * scale ? end.y < anchor.y : end.x < anchor.x;
            if (drag || word) {
                released = clock;
                selectedWindow = GetForegroundWindow();
                finalNeeded = true;
                queryAt = clock + .012;
                if (pose.visible)
                    pose.leave = clock + .32;
                if (drag)
                    lastTap = -5;
            }
            down = false;
            word = false;
            dirty = true;
            next = 0;
        }
        if (flags & (RI_MOUSE_WHEEL | RI_MOUSE_HWHEEL))
            clearSelection();
    }
    void mark(Surface &surface, const Marker &marker, int side, double opacity) {
        int w = 2 * int(ceil(13 * scale)), h = 2 * int(ceil(marker.half + 10 * scale));
        POINT center{LONG(round(marker.x)), LONG(round(marker.y))};
        if (surface.allocate(w, h, scale)) {
            surface.raster.bracket(side, opacity, marker.half / scale, (marker.x - center.x) / scale,
                                   (marker.y - center.y) / scale);
            surface.show(center);
        }
    }
    void drawSelection(POINT p, double clock) {
        if (down) {
            if (clock - start > .4 && !(GetAsyncKeyState(VK_LBUTTON) & 0x8000)) {
                clearSelection();
                return;
            }
            end = p;
            if (!drag && len(p.x - anchor.x, p.y - anchor.y) > 3 * scale) {
                drag = true;
                selectedWindow = GetForegroundWindow();
                CURSORINFO ci{};
                probing = probing || role(ci) == 1;
            }
            reverse = abs(end.y - anchor.y) > 10 * scale ? end.y < anchor.y : end.x < anchor.x;
        }
        if (selectedWindow && selectedWindow != GetForegroundWindow()) {
            clearSelection();
            return;
        }
        if (job && job->ready.load()) {
            if (jobNumber == generation && job->owner == selectedWindow && (down || clock - released < .48)) {
                if (job->count) {
                    pose.place(job->lines.data(), job->count, scale, clock);
                    probing = true;
                    if (!down) {
                        pose.leave = clock + .30;
                        if (job->finalSample) {
                            count = job->count;
                            rects = job->lines;
                            sweepAt = clock;
                        }
                    }
                } else if (down && pose.visible && clock - pose.updated > .1 && pose.leave < 0)
                    pose.leave = clock;
            }
            job.reset();
        }
        if (!down && clock - released > .46)
            finalNeeded = false;
        bool moved = end.x != sampled.x || end.y != sampled.y;
        if (!job && selectedWindow && clock >= queryAt &&
            (finalNeeded || (down && drag && (moved || clock - queryAt > .12)))) {
            sampled = end;
            job = SelectionQuery::request(selectedWindow, anchor, end, !down);
            jobNumber = generation;
            finalNeeded = false;
            queryAt = clock + (probing ? .032 : .135);
        }
        if (pose.visible) {
            double alpha = pose.opacity(clock);
            if (pose.leave >= 0 && clock >= pose.leave + .235) {
                first.hide();
                last.hide();
                pose = {};
            } else {
                mark(first, pose.left, -1, alpha);
                mark(last, pose.right, 1, alpha);
            }
        }
        if (count) {
            double u = (clock - sweepAt) / .46;
            for (int i = 0; i < count; i++) {
                auto &line = lines[i];
                auto r = rects[i];
                if (u >= 1) {
                    line.hide();
                    continue;
                }
                if (line.allocate(r.right - r.left, 2 * int(ceil(2 * scale)), scale)) {
                    line.raster.sweep(u, reverse);
                    line.show({r.left + (r.right - r.left) / 2, r.bottom - 1});
                }
            }
            if (u >= 1)
                count = 0;
        }
        if (!down && !finalNeeded && !job && !pose.visible && !count)
            drag = false;
    }
    void update(double clock, bool custom, const Pointers &pointers, double frame) {
        if (clock < next && !dirty)
            return;
        if (dirty && clock - lastFrame < .004 && next > clock) {
            next = min(next, lastFrame + .004);
            dirty = false;
            return;
        }
        lastFrame = clock;
        CURSORINFO info{};
        int kind = role(info);
        POINT p = info.ptScreenPos;
        if (kind == -2 && !GetCursorPos(&p)) {
            reset();
            next = clock + .1;
            return;
        }
        bool moving = p.x != painted.x || p.y != painted.y;
        if (selection && (down || drag || count || job || finalNeeded || pose.visible))
            drawSelection(p, clock);
        bool glyph =
            basic && custom && pointers.applied && pointers.dynamic && kind >= 0 && pointers.supported[kind];
        if (glyph) {
            bool change = kind != motion.role;
            motion.change(kind, clock);
            if (change || dirty || moving || motion.active(clock) || !cursor.visible ||
                clock - motion.click < .39 || clock - motion.changed < .24) {
                if (!cursor.square(scale)) {
                    failed = true;
                    return;
                }
                cursor.raster.pointer(motion, clock);
                if (!cursor.show(p)) {
                    failed = true;
                    return;
                }
            }
        } else if (basic && kind != -2 && clock - motion.click < .28) {
            motion.role = -1;
            if (cursor.square(scale)) {
                cursor.raster.pulse((clock - motion.click) / .28);
                cursor.show(p);
            }
        } else {
            cursor.hide();
            motion.role = -1;
        }
        painted = p;
        dirty = false;
        bool anim = (basic && motion.active(clock)) || (drag && down) || count || pose.visible ||
                    finalNeeded || (job && clock - released < .48);
        next = clock + (anim ? min(frame, .011) : basic ? .07 : .25);
    }
};
