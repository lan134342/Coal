#pragma once
#include <objbase.h>
#include <oleauto.h>
#include <UIAutomation.h>
#include <wrl/client.h>
#include <atomic>
#include <memory>
using Microsoft::WRL::ComPtr;

// Only screen rectangles cross the worker boundary. Never read text or the clipboard.
struct SelectionQuery {
    HWND owner{};
    POINT anchor{}, end{};
    std::array<RECT, 12> lines{};
    int count = 0;
    bool finalSample = false;
    std::atomic<bool> ready{false};
    static bool nearPoint(RECT r, POINT p) {
        LONG pad = std::clamp<LONG>(r.bottom - r.top, 12, 54);
        return p.x >= r.left - pad && p.x <= r.right + pad && p.y >= r.top - pad && p.y <= r.bottom + pad;
    }
    // Some providers split one line at font/style runs. Geometry is independent
    // of drag direction. Retain both ends, even for selections over 12 lines.
    bool collect(const double *vals, ULONG total) {
        count = 0;
        bool nearby = false;
        std::vector<RECT> rows;
        for (ULONG i = 0; i + 3 < total && i < 65536; i += 4) {
            double x = vals[i], y = vals[i + 1], w = vals[i + 2], h = vals[i + 3];
            if (!(abs(x) < 100000 && abs(y) < 100000 && w >= 1 && w <= 8192 && h > 3 && h < 300))
                continue;
            RECT r{LONG(round(x)), LONG(round(y)), LONG(round(x + w)), LONG(round(y + h))};
            if (r.right <= r.left)
                continue;
            nearby |= nearPoint(r, anchor) || nearPoint(r, end);
            rows.push_back(r);
        }
        if (!nearby || rows.empty())
            return false;
        std::sort(rows.begin(), rows.end(),
                  [](RECT a, RECT b) { return a.top == b.top ? a.left < b.left : a.top < b.top; });
        for (auto r : rows) {
            if (count) {
                RECT &prev = lines[count - 1];
                LONG overlap = min(r.bottom, prev.bottom) - max(r.top, prev.top);
                if (2 * overlap >= min(r.bottom - r.top, prev.bottom - prev.top)) {
                    prev.left = min(prev.left, r.left);
                    prev.top = min(prev.top, r.top);
                    prev.right = max(prev.right, r.right);
                    prev.bottom = max(prev.bottom, r.bottom);
                    continue;
                }
            }
            if (count < int(lines.size()))
                lines[count++] = r;
            else
                lines.back() = r;
        }
        return count > 0;
    }
    bool consider(IUIAutomationElement *el) {
        BOOL password = TRUE;
        if (!el || FAILED(el->get_CurrentIsPassword(&password)) || password)
            return false;
        ComPtr<IUIAutomationTextPattern> text;
        if (FAILED(el->GetCurrentPatternAs(UIA_TextPatternId, IID_PPV_ARGS(&text))) || !text)
            return false;
        ComPtr<IUIAutomationTextRangeArray> ranges;
        int n = 0;
        if (FAILED(text->GetSelection(&ranges)) || !ranges || FAILED(ranges->get_Length(&n)) || n < 1)
            return false;
        ComPtr<IUIAutomationTextRange> range;
        if (FAILED(ranges->GetElement(0, &range)) || !range)
            return false;
        int order = 0;
        if (FAILED(range->CompareEndpoints(TextPatternRangeEndpoint_Start, range.Get(),
                                           TextPatternRangeEndpoint_End, &order)) ||
            !order)
            return false;
        SAFEARRAY *arr = nullptr;
        if (FAILED(range->GetBoundingRectangles(&arr)) || !arr)
            return false;
        double *vals = nullptr;
        bool found = false;
        if (SafeArrayGetDim(arr) == 1 && SafeArrayGetElemsize(arr) == sizeof(double) &&
            SUCCEEDED(SafeArrayAccessData(arr, (void **)&vals))) {
            found = collect(vals, arr->rgsabound[0].cElements);
            SafeArrayUnaccessData(arr);
        }
        SafeArrayDestroy(arr);
        return found;
    }
    void query() {
        if (!owner || owner != GetForegroundWindow())
            return;
        ComPtr<IUIAutomation> ui;
        if (FAILED(CoCreateInstance(CLSID_CUIAutomation8, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&ui))))
            return;
        ComPtr<IUIAutomation2> v2;
        if (SUCCEEDED(ui.As(&v2))) {
            v2->put_ConnectionTimeout(120);
            v2->put_TransactionTimeout(120);
        }
        ComPtr<IUIAutomationElement> el;
        if (SUCCEEDED(ui->GetFocusedElement(&el)) && consider(el.Get()))
            return;
        // Browser text fragments usually delegate selection to a document ancestor.
        el.Reset();
        if (FAILED(ui->ElementFromPoint(anchor, &el)) || !el)
            return;
        ComPtr<IUIAutomationTreeWalker> walker;
        if (FAILED(ui->get_RawViewWalker(&walker)) || !walker)
            return;
        for (int i = 0; i < 8 && el; i++) {
            if (consider(el.Get()))
                return;
            ComPtr<IUIAutomationElement> parent;
            if (FAILED(walker->GetParentElement(el.Get(), &parent)))
                break;
            el = parent;
        }
    }
    static void CALLBACK worker(PTP_CALLBACK_INSTANCE, void *arg) {
        std::unique_ptr<std::shared_ptr<SelectionQuery>> ref((std::shared_ptr<SelectionQuery> *)arg);
        HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        if (SUCCEEDED(hr)) {
            (*ref)->query();
            CoUninitialize();
        }
        (*ref)->ready.store(true);
    }
    static std::shared_ptr<SelectionQuery> request(HWND owner, POINT a, POINT p, bool final) {
        auto q = std::make_shared<SelectionQuery>();
        q->owner = owner;
        q->anchor = a;
        q->end = p;
        q->finalSample = final;
        auto ref = new std::shared_ptr<SelectionQuery>(q);
        if (!TrySubmitThreadpoolCallback(worker, ref, nullptr)) {
            delete ref;
            return {};
        }
        return q;
    }
};
struct Marker {
    double x = 0, y = 0, half = 0;
};
struct SelectionPose {
    Marker left{}, right{};
    double appear = -10, leave = -10, updated = -10;
    bool visible = false;
    static Marker boundary(RECT r, bool right, double s) {
        return {(right ? r.right : r.left) + (right ? 1 : -1) * 3.5 * s, (r.top + r.bottom) * .5,
                lim(.5 * (r.bottom - r.top) + .7 * s, 5 * s, 138 * s)};
    }
    void place(const RECT *rows, int n, double s, double time) {
        if (n <= 0)
            return;
        // Stay anchored to the highlighted glyphs, never animate from a raw mouse position.
        left = boundary(rows[0], false, s);
        right = boundary(rows[n - 1], true, s);
        if (!visible) {
            appear = time;
            leave = -10;
        } else if (leave >= 0) {
            // Reacquire a range without restarting from zero or jumping to full opacity.
            double level = opacity(time);
            double lo = 0, hi = 1;
            for (int i = 0; i < 12; i++) {
                double mid = (lo + hi) * .5;
                if (ease(mid) < level)
                    lo = mid;
                else
                    hi = mid;
            }
            appear = time - .155 * (lo + hi) * .5;
            leave = -10;
        }
        updated = time;
        visible = true;
    }
    double opacity(double t) const {
        if (!visible)
            return 0;
        return sm(0, .155, t - appear) * (leave < 0 ? 1 : 1 - sm(0, .235, t - leave));
    }
};
