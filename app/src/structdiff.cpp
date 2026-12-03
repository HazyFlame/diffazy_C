#include "structdiff.h"

#include <algorithm>
#include <map>
#include <set>

#include "util.h"

namespace sdiff {
namespace {

using jsonx::Type;
using jsonx::Value;

struct NaturalCmp {
    bool operator()(const std::string& a, const std::string& b) const {
        return util::naturalLess(a, b);
    }
};

// Field names commonly used as a primary key in API payloads / configs.
const char* kPreferredKeys[] = {"id",  "_id", "key",  "sku",  "code",
                                "uuid", "name", "slug", "email", "ref"};
const size_t kPreferredCount = sizeof(kPreferredKeys) / sizeof(kPreferredKeys[0]);

void addRow(Result& out, diff::Kind k, const std::string& key, const std::string& aVal,
            const std::string& bVal, bool hasA = true, bool hasB = true) {
    Row r;
    r.kind = k;
    r.key = key;
    r.aVal = aVal;
    r.bVal = bVal;
    r.hasA = hasA;
    r.hasB = hasB;
    out.rows.push_back(r);
}

void tally(Result& out) {
    for (size_t i = 0; i < out.rows.size(); ++i) {
        switch (out.rows[i].kind) {
            case diff::Kind::Same: ++out.same; break;
            case diff::Kind::Added: ++out.added; break;
            case diff::Kind::Removed: ++out.removed; break;
            case diff::Kind::Changed: ++out.changed; break;
            default: break;
        }
    }
}

std::string clip(const std::string& s, size_t n = 200) {
    if (s.size() <= n) return s;
    return s.substr(0, n) + " ...";
}

int rankOfKey(const std::string& name) {
    for (size_t i = 0; i < kPreferredCount; ++i) {
        if (name == kPreferredKeys[i]) return int(i);
    }
    return int(kPreferredCount) + 1;
}

// ---------------------------------------------------------------------- JSON

std::string jsonVal(const Value& v) { return clip(jsonx::compact(v)); }

void emitJsonSubtree(const Value& v, const std::string& path, bool isA, Result& out) {
    switch (v.type) {
        case Type::Object: {
            if (v.members.empty()) {
                addRow(out, isA ? diff::Kind::Removed : diff::Kind::Added, path, "{}", "{}", isA, !isA);
                return;
            }
            for (size_t i = 0; i < v.members.size(); ++i) {
                std::string child =
                    path.empty() ? v.members[i].first : path + "." + v.members[i].first;
                emitJsonSubtree(v.members[i].second, child, isA, out);
            }
            return;
        }
        case Type::Array: {
            if (v.items.empty()) {
                addRow(out, isA ? diff::Kind::Removed : diff::Kind::Added, path, "[]", "[]", isA, !isA);
                return;
            }
            for (size_t i = 0; i < v.items.size(); ++i) {
                emitJsonSubtree(v.items[i], path + "[" + std::to_string(i + 1) + "]", isA, out);
            }
            return;
        }
        default:
            addRow(out, isA ? diff::Kind::Removed : diff::Kind::Added, path, jsonVal(v), jsonVal(v), isA,
                   !isA);
    }
}

void walkJson(const Value& a, const Value& b, const std::string& path, Result& out,
              const Options& opt);

// Returns a field name that identifies elements of both arrays, or "".
std::string identityField(const std::vector<const Value*>& a, const std::vector<const Value*>& b) {
    if (a.empty() || b.empty()) return "";
    for (size_t i = 0; i < a.size(); ++i)
        if (a[i]->type != Type::Object) return "";
    for (size_t i = 0; i < b.size(); ++i)
        if (b[i]->type != Type::Object) return "";

    std::vector<std::string> cands;
    for (size_t i = 0; i < a[0]->members.size(); ++i) {
        const std::string& nm = a[0]->members[i].first;
        if (a[0]->members[i].second.type == Type::Object || a[0]->members[i].second.type == Type::Array)
            continue;
        bool ok = true;
        auto scan = [&](const std::vector<const Value*>& v) {
            for (size_t k = 0; k < v.size() && ok; ++k) {
                bool found = false;
                for (size_t m = 0; m < v[k]->members.size(); ++m) {
                    if (v[k]->members[m].first == nm) {
                        const Value& fv = v[k]->members[m].second;
                        if (fv.type == Type::Object || fv.type == Type::Array) ok = false;
                        found = true;
                        break;
                    }
                }
                if (!found) ok = false;
            }
        };
        scan(a);
        scan(b);
        if (ok) cands.push_back(nm);
    }
    std::stable_sort(cands.begin(), cands.end(), [](const std::string& x, const std::string& y) {
        int rx = rankOfKey(x), ry = rankOfKey(y);
        if (rx != ry) return rx < ry;
        return util::naturalLess(x, y);
    });

    for (size_t c = 0; c < cands.size(); ++c) {
        const std::string& nm = cands[c];
        bool unique = true;
        // Uniqueness must hold *within* each array, so the sets are separate.
        auto scanUnique = [&](const std::vector<const Value*>& v) {
            std::set<std::string> seen;
            for (size_t k = 0; k < v.size() && unique; ++k) {
                std::string val;
                for (size_t m = 0; m < v[k]->members.size(); ++m) {
                    if (v[k]->members[m].first == nm) {
                        val = jsonx::compact(v[k]->members[m].second);
                        break;
                    }
                }
                if (!seen.insert(val).second) unique = false;
            }
        };
        scanUnique(a);
        scanUnique(b);
        if (unique) return nm;
    }
    return "";
}

std::string idLabel(const Value& element, const std::string& field) {
    for (size_t m = 0; m < element.members.size(); ++m) {
        if (element.members[m].first == field) {
            const Value& fv = element.members[m].second;
            if (fv.type == Type::String) return clip(fv.text, 40);
            return clip(jsonx::compact(fv), 40);
        }
    }
    return "";
}

std::string memberId(const Value& element, const std::string& field) {
    for (size_t m = 0; m < element.members.size(); ++m) {
        if (element.members[m].first == field) return jsonx::compact(element.members[m].second);
    }
    return "";
}

void walkJsonArray(const Value& a, const Value& b, const std::string& path, Result& out,
                   const Options& opt) {
    if (a.items.empty() && b.items.empty()) {
        addRow(out, diff::Kind::Same, path, "[]", "[]");
        return;
    }
    std::vector<const Value*> av, bv;
    for (size_t i = 0; i < a.items.size(); ++i) av.push_back(&a.items[i]);
    for (size_t i = 0; i < b.items.size(); ++i) bv.push_back(&b.items[i]);

    // 1) order matters -> compare position by position
    if (!opt.sortArrays) {
        size_t paired = std::min(av.size(), bv.size());
        for (size_t k = 0; k < paired; ++k)
            walkJson(*av[k], *bv[k], path + "[" + std::to_string(k + 1) + "]", out, opt);
        for (size_t k = paired; k < av.size(); ++k)
            emitJsonSubtree(*av[k], path + "[" + std::to_string(k + 1) + "]", true, out);
        for (size_t k = paired; k < bv.size(); ++k)
            emitJsonSubtree(*bv[k], path + "[" + std::to_string(k + 1) + "]", false, out);
        return;
    }

    // 2) order does not matter -> match by an identity field when there is one
    std::string idf = identityField(av, bv);
    if (!idf.empty()) {
        std::map<std::string, const Value*, NaturalCmp> am, bm;
        for (size_t i = 0; i < av.size(); ++i) am[memberId(*av[i], idf)] = av[i];
        for (size_t i = 0; i < bv.size(); ++i) bm[memberId(*bv[i], idf)] = bv[i];
        std::set<std::string, NaturalCmp> keys;
        for (auto& kv : am) keys.insert(kv.first);
        for (auto& kv : bm) keys.insert(kv.first);
        for (auto& k : keys) {
            auto ia = am.find(k);
            auto ib = bm.find(k);
            std::string child = path + "[" + (ia != am.end() ? idLabel(*ia->second, idf)
                                                             : idLabel(*ib->second, idf)) +
                                "]";
            if (ia != am.end() && ib != bm.end()) {
                walkJson(*ia->second, *ib->second, child, out, opt);
            } else if (ia != am.end()) {
                emitJsonSubtree(*ia->second, child, true, out);
            } else {
                emitJsonSubtree(*ib->second, child, false, out);
            }
        }
        return;
    }

    // 3) fall back to sorting by content and aligning with an LCS
    auto byContent = [](const Value* x, const Value* y) {
        return util::naturalLess(jsonx::compact(*x), jsonx::compact(*y));
    };
    std::stable_sort(av.begin(), av.end(), byContent);
    std::stable_sort(bv.begin(), bv.end(), byContent);

    std::vector<std::string> ca, cb;
    for (size_t i = 0; i < av.size(); ++i) ca.push_back(jsonx::compact(*av[i]));
    for (size_t i = 0; i < bv.size(); ++i) cb.push_back(jsonx::compact(*bv[i]));

    std::vector<diff::Edit> script = diff::editScript(ca, cb);
    int idx = 0;
    size_t i = 0;
    while (i < script.size()) {
        if (script[i].op == '=') {
            ++idx;
            walkJson(*av[size_t(script[i].a)], *bv[size_t(script[i].b)],
                     path + "[" + std::to_string(idx) + "]", out, opt);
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
            ++idx;
            walkJson(*av[size_t(del[k])], *bv[size_t(add[k])], path + "[" + std::to_string(idx) + "]",
                     out, opt);
        }
        for (size_t k = paired; k < del.size(); ++k) {
            ++idx;
            emitJsonSubtree(*av[size_t(del[k])], path + "[" + std::to_string(idx) + "]", true, out);
        }
        for (size_t k = paired; k < add.size(); ++k) {
            ++idx;
            emitJsonSubtree(*bv[size_t(add[k])], path + "[" + std::to_string(idx) + "]", false, out);
        }
    }
}

void walkJson(const Value& a, const Value& b, const std::string& path, Result& out,
              const Options& opt) {
    if (a.type == Type::Object && b.type == Type::Object) {
        if (a.members.empty() && b.members.empty()) {
            addRow(out, diff::Kind::Same, path, "{}", "{}");
            return;
        }
        std::map<std::string, const Value*, NaturalCmp> am, bm;
        for (size_t i = 0; i < a.members.size(); ++i) am[a.members[i].first] = &a.members[i].second;
        for (size_t i = 0; i < b.members.size(); ++i) bm[b.members[i].first] = &b.members[i].second;

        std::vector<std::string> order;
        if (opt.sortKeys) {
            std::set<std::string, NaturalCmp> keys;
            for (auto& kv : am) keys.insert(kv.first);
            for (auto& kv : bm) keys.insert(kv.first);
            order.assign(keys.begin(), keys.end());
        } else {
            for (size_t i = 0; i < a.members.size(); ++i) order.push_back(a.members[i].first);
            for (size_t i = 0; i < b.members.size(); ++i) {
                if (am.find(b.members[i].first) == am.end()) order.push_back(b.members[i].first);
            }
        }

        for (size_t i = 0; i < order.size(); ++i) {
            const std::string& k = order[i];
            auto ia = am.find(k);
            auto ib = bm.find(k);
            std::string child = path.empty() ? k : path + "." + k;
            if (ia != am.end() && ib != bm.end()) {
                walkJson(*ia->second, *ib->second, child, out, opt);
            } else if (ia != am.end()) {
                emitJsonSubtree(*ia->second, child, true, out);
            } else {
                emitJsonSubtree(*ib->second, child, false, out);
            }
        }
        return;
    }

    if (a.type == Type::Array && b.type == Type::Array) {
        walkJsonArray(a, b, path, out, opt);
        return;
    }

    if (a.type == Type::Object || b.type == Type::Object || a.type == Type::Array ||
        b.type == Type::Array) {
        addRow(out, diff::Kind::Changed, path, jsonVal(a), jsonVal(b));
        return;
    }

    std::string va = jsonVal(a);
    std::string vb = jsonVal(b);
    bool same = util::normalizeForCompare(va, opt.ignoreCase, opt.ignoreSpace) ==
                util::normalizeForCompare(vb, opt.ignoreCase, opt.ignoreSpace);
    addRow(out, same ? diff::Kind::Same : diff::Kind::Changed, path, va, vb);
}

// ----------------------------------------------------------------------- XML

std::string attrOf(const xmlx::Node& n, const std::string& name, bool& found) {
    for (size_t i = 0; i < n.attrs.size(); ++i) {
        if (n.attrs[i].first == name) {
            found = true;
            return n.attrs[i].second;
        }
    }
    found = false;
    return "";
}

std::string xmlIdentityAttr(const std::vector<const xmlx::Node*>& a,
                            const std::vector<const xmlx::Node*>& b) {
    if (a.empty() || b.empty()) return "";
    std::vector<std::string> cands;
    for (size_t i = 0; i < a[0]->attrs.size(); ++i) {
        const std::string& nm = a[0]->attrs[i].first;
        bool ok = true;
        auto has = [&](const std::vector<const xmlx::Node*>& v) {
            for (size_t k = 0; k < v.size() && ok; ++k) {
                bool f = false;
                attrOf(*v[k], nm, f);
                if (!f) ok = false;
            }
        };
        has(a);
        has(b);
        if (ok) cands.push_back(nm);
    }
    std::stable_sort(cands.begin(), cands.end(), [](const std::string& x, const std::string& y) {
        int rx = rankOfKey(x), ry = rankOfKey(y);
        if (rx != ry) return rx < ry;
        return util::naturalLess(x, y);
    });
    for (size_t c = 0; c < cands.size(); ++c) {
        bool unique = true;
        auto scan = [&](const std::vector<const xmlx::Node*>& v) {
            std::set<std::string> seen;
            for (size_t k = 0; k < v.size() && unique; ++k) {
                bool f = false;
                std::string val = attrOf(*v[k], cands[c], f);
                if (!seen.insert(val).second) unique = false;
            }
        };
        scan(a);
        scan(b);
        if (unique) return cands[c];
    }
    return "";
}

void emitXmlSubtree(const xmlx::Node& n, const std::string& path, bool isA, Result& out) {
    auto kind = isA ? diff::Kind::Removed : diff::Kind::Added;
    for (size_t i = 0; i < n.attrs.size(); ++i) {
        addRow(out, kind, path + "/@" + n.attrs[i].first, "\"" + n.attrs[i].second + "\"",
               "\"" + n.attrs[i].second + "\"", isA, !isA);
    }
    if (n.hasText) {
        addRow(out, kind, path + "/text()", "\"" + n.text + "\"", "\"" + n.text + "\"", isA, !isA);
    }
    if (n.children.empty()) {
        if (!n.hasText && n.attrs.empty()) addRow(out, kind, path, "<empty/>", "<empty/>", isA, !isA);
        return;
    }
    std::map<std::string, int> total;
    for (size_t i = 0; i < n.children.size(); ++i) total[n.children[i].name]++;
    std::map<std::string, int> seen;
    for (size_t i = 0; i < n.children.size(); ++i) {
        const xmlx::Node& c = n.children[i];
        int idx = ++seen[c.name];
        std::string child = path + "/" + c.name;
        if (total[c.name] > 1) child += "[" + std::to_string(idx) + "]";
        emitXmlSubtree(c, child, isA, out);
    }
}

void walkXml(const xmlx::Node& a, const xmlx::Node& b, const std::string& path, Result& out,
             const Options& opt);

void walkXmlGroup(const std::vector<const xmlx::Node*>& av, const std::vector<const xmlx::Node*>& bv,
                  const std::string& basePath, const std::string& name, Result& out,
                  const Options& opt) {
    bool multi = (av.size() > 1 || bv.size() > 1);
    auto makePath = [&](int idx) {
        std::string p = basePath + "/" + name;
        if (multi) p += "[" + std::to_string(idx) + "]";
        return p;
    };

    if (!opt.sortArrays) {
        size_t paired = std::min(av.size(), bv.size());
        for (size_t k = 0; k < paired; ++k)
            walkXml(*av[k], *bv[k], makePath(int(k) + 1), out, opt);
        for (size_t k = paired; k < av.size(); ++k)
            emitXmlSubtree(*av[k], makePath(int(k) + 1), true, out);
        for (size_t k = paired; k < bv.size(); ++k)
            emitXmlSubtree(*bv[k], makePath(int(k) + 1), false, out);
        return;
    }

    std::string ida = xmlIdentityAttr(av, bv);
    if (!ida.empty()) {
        std::map<std::string, const xmlx::Node*, NaturalCmp> am, bm;
        for (size_t i = 0; i < av.size(); ++i) {
            bool f = false;
            am[attrOf(*av[i], ida, f)] = av[i];
        }
        for (size_t i = 0; i < bv.size(); ++i) {
            bool f = false;
            bm[attrOf(*bv[i], ida, f)] = bv[i];
        }
        std::set<std::string, NaturalCmp> keys;
        for (auto& kv : am) keys.insert(kv.first);
        for (auto& kv : bm) keys.insert(kv.first);
        int idx = 0;
        for (auto& k : keys) {
            ++idx;
            auto ia = am.find(k);
            auto ib = bm.find(k);
            std::string p = makePath(idx);
            if (ia != am.end() && ib != bm.end()) walkXml(*ia->second, *ib->second, p, out, opt);
            else if (ia != am.end()) emitXmlSubtree(*ia->second, p, true, out);
            else emitXmlSubtree(*ib->second, p, false, out);
        }
        return;
    }

    std::vector<std::string> ca, cb;
    for (size_t i = 0; i < av.size(); ++i) ca.push_back(xmlx::compact(*av[i]));
    for (size_t i = 0; i < bv.size(); ++i) cb.push_back(xmlx::compact(*bv[i]));

    std::vector<diff::Edit> script = diff::editScript(ca, cb);
    int idx = 0;
    size_t i = 0;
    while (i < script.size()) {
        if (script[i].op == '=') {
            ++idx;
            walkXml(*av[size_t(script[i].a)], *bv[size_t(script[i].b)], makePath(idx), out, opt);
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
            ++idx;
            walkXml(*av[size_t(del[k])], *bv[size_t(add[k])], makePath(idx), out, opt);
        }
        for (size_t k = paired; k < del.size(); ++k) {
            ++idx;
            emitXmlSubtree(*av[size_t(del[k])], makePath(idx), true, out);
        }
        for (size_t k = paired; k < add.size(); ++k) {
            ++idx;
            emitXmlSubtree(*bv[size_t(add[k])], makePath(idx), false, out);
        }
    }
}

void walkXml(const xmlx::Node& a, const xmlx::Node& b, const std::string& path, Result& out,
             const Options& opt) {
    std::map<std::string, std::string, NaturalCmp> am, bm;
    for (size_t i = 0; i < a.attrs.size(); ++i) am[a.attrs[i].first] = a.attrs[i].second;
    for (size_t i = 0; i < b.attrs.size(); ++i) bm[b.attrs[i].first] = b.attrs[i].second;

    std::vector<std::string> order;
    if (opt.sortKeys) {
        std::set<std::string, NaturalCmp> keys;
        for (auto& kv : am) keys.insert(kv.first);
        for (auto& kv : bm) keys.insert(kv.first);
        order.assign(keys.begin(), keys.end());
    } else {
        for (size_t i = 0; i < a.attrs.size(); ++i) order.push_back(a.attrs[i].first);
        for (size_t i = 0; i < b.attrs.size(); ++i) {
            if (am.find(b.attrs[i].first) == am.end()) order.push_back(b.attrs[i].first);
        }
    }
    for (size_t i = 0; i < order.size(); ++i) {
        const std::string& k = order[i];
        auto ia = am.find(k);
        auto ib = bm.find(k);
        std::string key = path + "/@" + k;
        if (ia != am.end() && ib != bm.end()) {
            bool same = util::normalizeForCompare(ia->second, opt.ignoreCase, opt.ignoreSpace) ==
                        util::normalizeForCompare(ib->second, opt.ignoreCase, opt.ignoreSpace);
            addRow(out, same ? diff::Kind::Same : diff::Kind::Changed, key, "\"" + ia->second + "\"",
                   "\"" + ib->second + "\"");
        } else if (ia != am.end()) {
            addRow(out, diff::Kind::Removed, key, "\"" + ia->second + "\"", "", true, false);
        } else {
            addRow(out, diff::Kind::Added, key, "", "\"" + ib->second + "\"", false, true);
        }
    }

    if (a.hasText || b.hasText) {
        std::string key = path + "/text()";
        if (a.hasText && b.hasText) {
            bool same = util::normalizeForCompare(a.text, opt.ignoreCase, opt.ignoreSpace) ==
                        util::normalizeForCompare(b.text, opt.ignoreCase, opt.ignoreSpace);
            addRow(out, same ? diff::Kind::Same : diff::Kind::Changed, key, "\"" + a.text + "\"",
                   "\"" + b.text + "\"");
        } else if (a.hasText) {
            addRow(out, diff::Kind::Removed, key, "\"" + a.text + "\"", "", true, false);
        } else {
            addRow(out, diff::Kind::Added, key, "", "\"" + b.text + "\"", false, true);
        }
    }

    if (a.children.empty() && b.children.empty()) {
        if (!a.hasText && !b.hasText && a.attrs.empty() && b.attrs.empty())
            addRow(out, diff::Kind::Same, path, "<empty/>", "<empty/>");
        return;
    }

    std::map<std::string, std::vector<const xmlx::Node*>, NaturalCmp> ag, bg;
    for (size_t i = 0; i < a.children.size(); ++i) ag[a.children[i].name].push_back(&a.children[i]);
    for (size_t i = 0; i < b.children.size(); ++i) bg[b.children[i].name].push_back(&b.children[i]);

    std::vector<std::string> names;
    if (opt.sortArrays) {
        std::set<std::string, NaturalCmp> keys;
        for (auto& kv : ag) keys.insert(kv.first);
        for (auto& kv : bg) keys.insert(kv.first);
        names.assign(keys.begin(), keys.end());
    } else {
        for (size_t i = 0; i < a.children.size(); ++i) {
            const std::string& nm = a.children[i].name;
            if (std::find(names.begin(), names.end(), nm) == names.end()) names.push_back(nm);
        }
        for (size_t i = 0; i < b.children.size(); ++i) {
            const std::string& nm = b.children[i].name;
            if (std::find(names.begin(), names.end(), nm) == names.end()) names.push_back(nm);
        }
    }

    static const std::vector<const xmlx::Node*> kEmpty;
    for (size_t i = 0; i < names.size(); ++i) {
        const std::string& nm = names[i];
        auto ia = ag.find(nm);
        auto ib = bg.find(nm);
        const std::vector<const xmlx::Node*>& va = (ia != ag.end()) ? ia->second : kEmpty;
        const std::vector<const xmlx::Node*>& vb = (ib != bg.end()) ? ib->second : kEmpty;
        if (va.empty() && vb.empty()) continue;
        walkXmlGroup(va, vb, path, nm, out, opt);
    }
}

}  // namespace

Result diffJson(const jsonx::Value& a, const jsonx::Value& b, const Options& opt) {
    Result out;
    walkJson(a, b, "", out, opt);
    tally(out);
    return out;
}

Result diffXml(const xmlx::Node& a, const xmlx::Node& b, const Options& opt) {
    Result out;
    std::string rootPath = "/" + a.name;
    walkXml(a, b, rootPath, out, opt);
    tally(out);
    return out;
}

}  // namespace sdiff
