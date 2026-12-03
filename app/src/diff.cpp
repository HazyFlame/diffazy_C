#include "diff.h"

#include <algorithm>

#include "util.h"

namespace diff {
namespace {

// Greedy Myers with a windowed trace: round d only keeps the diagonal band
// [-d-1, d+1], so memory is O(D^2) rather than O(D*(N+M)).
struct MyersTrace {
    std::vector<std::vector<int>> snap;  // snap[d][j] == V[k], k = j - (d + 1)
    int offset = 0;
    int finalD = -1;
};

const int kMaxEditDistance = 2500;

bool computeTrace(const std::vector<std::string>& a, const std::vector<std::string>& b,
                  MyersTrace& out) {
    const int n = static_cast<int>(a.size());
    const int m = static_cast<int>(b.size());
    const int maxD = n + m;
    out.offset = maxD;
    out.snap.clear();
    std::vector<int> v(size_t(2 * maxD + 3), 0);

    for (int d = 0; d <= maxD; ++d) {
        if (d > kMaxEditDistance) return false;
        std::vector<int> s(size_t(2 * d + 3));
        for (int k = -d - 1; k <= d + 1; ++k) s[size_t(k + d + 1)] = v[size_t(out.offset + k)];
        out.snap.push_back(std::move(s));
        for (int k = -d; k <= d; k += 2) {
            int x;
            if (k == -d ||
                (k != d && v[size_t(out.offset + k - 1)] < v[size_t(out.offset + k + 1)])) {
                x = v[size_t(out.offset + k + 1)];
            } else {
                x = v[size_t(out.offset + k - 1)] + 1;
            }
            int y = x - k;
            while (x < n && y < m && a[size_t(x)] == b[size_t(y)]) {
                ++x;
                ++y;
            }
            v[size_t(out.offset + k)] = x;
            if (x >= n && y >= m) {
                out.finalD = d;
                return true;
            }
        }
    }
    return false;
}

}  // namespace

std::vector<Edit> editScript(const std::vector<std::string>& a,
                             const std::vector<std::string>& b) {
    std::vector<Edit> rev;
    MyersTrace mt;
    if (!computeTrace(a, b, mt)) return rev;

    int x = static_cast<int>(a.size());
    int y = static_cast<int>(b.size());
    for (int d = mt.finalD; d >= 0; --d) {
        const std::vector<int>& s = mt.snap[size_t(d)];
        auto get = [&s, d](int k) { return s[size_t(k + d + 1)]; };
        int k = x - y;
        int prevK;
        if (k == -d || (k != d && get(k - 1) < get(k + 1))) {
            prevK = k + 1;
        } else {
            prevK = k - 1;
        }
        int prevX = get(prevK);
        int prevY = prevX - prevK;
        while (x > prevX && y > prevY) {
            Edit e;
            e.op = '=';
            e.a = x - 1;
            e.b = y - 1;
            rev.push_back(e);
            --x;
            --y;
        }
        if (d > 0) {
            Edit e;
            if (x == prevX) {
                e.op = '+';
                e.b = y - 1;
                --y;
            } else {
                e.op = '-';
                e.a = x - 1;
                --x;
            }
            rev.push_back(e);
        }
        x = prevX;
        y = prevY;
    }
    std::reverse(rev.begin(), rev.end());
    return rev;
}

Result alignByLine(const std::vector<std::string>& a, const std::vector<std::string>& b,
                   const Options& opt) {
    std::vector<std::string> na, nb;
    na.reserve(a.size());
    nb.reserve(b.size());
    for (size_t i = 0; i < a.size(); ++i)
        na.push_back(util::normalizeForCompare(a[i], opt.ignoreCase, opt.ignoreSpace));
    for (size_t i = 0; i < b.size(); ++i)
        nb.push_back(util::normalizeForCompare(b[i], opt.ignoreCase, opt.ignoreSpace));

    std::vector<Edit> script = editScript(na, nb);
    Result res;

    if (script.empty() && (!a.empty() || !b.empty())) {
        // Edit distance above the cap (or nothing in common): pair by position.
        size_t paired = std::min(a.size(), b.size());
        for (size_t k = 0; k < paired; ++k) {
            Row r;
            r.kind = Kind::Changed;
            r.a = int(k);
            r.b = int(k);
            res.rows.push_back(r);
        }
        for (size_t k = paired; k < a.size(); ++k) {
            Row r;
            r.kind = Kind::Removed;
            r.a = int(k);
            res.rows.push_back(r);
        }
        for (size_t k = paired; k < b.size(); ++k) {
            Row r;
            r.kind = Kind::Added;
            r.b = int(k);
            res.rows.push_back(r);
        }
    } else {
        size_t i = 0;
        while (i < script.size()) {
            if (script[i].op == '=') {
                Row r;
                r.kind = Kind::Same;
                r.a = script[i].a;
                r.b = script[i].b;
                res.rows.push_back(r);
                ++i;
                continue;
            }
            std::vector<int> del, add;
            while (i < script.size() && script[i].op != '=') {
                if (script[i].op == '-') del.push_back(script[i].a);
                else add.push_back(script[i].b);
                ++i;
            }
            size_t paired = std::min(del.size(), add.size());
            for (size_t k = 0; k < paired; ++k) {
                Row r;
                r.kind = Kind::Changed;
                r.a = del[k];
                r.b = add[k];
                res.rows.push_back(r);
            }
            for (size_t k = paired; k < del.size(); ++k) {
                Row r;
                r.kind = Kind::Removed;
                r.a = del[k];
                res.rows.push_back(r);
            }
            for (size_t k = paired; k < add.size(); ++k) {
                Row r;
                r.kind = Kind::Added;
                r.b = add[k];
                res.rows.push_back(r);
            }
        }
    }

    for (size_t k = 0; k < res.rows.size(); ++k) {
        switch (res.rows[k].kind) {
            case Kind::Same: ++res.same; break;
            case Kind::Added: ++res.added; break;
            case Kind::Removed: ++res.removed; break;
            case Kind::Changed: ++res.changed; break;
            default: break;
        }
    }
    return res;
}

}  // namespace diff
