// test_engine.cpp - headless checks for the parser / normaliser / diff engines.
#include <cstdio>
#include <string>
#include <vector>

#include "diff.h"
#include "json.h"
#include "normalize.h"
#include "structdiff.h"
#include "util.h"
#include "xml.h"

static int g_fail = 0;
static int g_pass = 0;

#define CHECK(cond, msg)                                                 \
    do {                                                                 \
        if (cond) {                                                      \
            ++g_pass;                                                    \
        } else {                                                         \
            ++g_fail;                                                    \
            std::printf("FAIL: %s  (line %d)\n", msg, __LINE__);         \
        }                                                                \
    } while (0)

static sdiff::Result diffDocs(const std::string& a, const std::string& b) {
    cmp::Options o;
    cmp::Doc da = cmp::build(a, o);
    cmp::Doc db = cmp::build(b, o);
    sdiff::Options so;
    so.sortKeys = o.sortKeys;
    so.sortArrays = o.sortArrays;
    if (da.format == cmp::Format::Json && db.format == cmp::Format::Json)
        return sdiff::diffJson(da.json, db.json, so);
    return sdiff::diffXml(da.xml, db.xml, so);
}

static void testJson() {
    const char* src = R"({"b":2,"a":{"y":[3,1,2],"x":"hi"},"c":null})";
    jsonx::Value v;
    std::string err;
    CHECK(jsonx::parse(src, v, err), "json parses");
    jsonx::FormatOptions fo;
    std::string p = jsonx::pretty(v, fo);
    CHECK(p.find("\"a\"") < p.find("\"b\""), "json keys sorted");
    CHECK(p.find("1,\n") != std::string::npos, "json array sorted numerically");

    jsonx::Value u;
    CHECK(jsonx::parse(R"("a\nb\u00e9")", u, err), "json string parses");
    CHECK(u.text == "a\nb\xc3\xa9", "json unicode decoded to utf-8");

    jsonx::Value bad;
    CHECK(!jsonx::parse("{\"a\":1,}", bad, err), "json trailing comma rejected");
    CHECK(!err.empty(), "json error message present");
}

static void testXmlPretty() {
    const char* src =
        "<root b=\"2\" a=\"1\">\n  <item id=\"2\">two</item>\n  <item id=\"1\">one</item>\n</root>";
    xmlx::Node n;
    std::string err;
    CHECK(xmlx::parse(src, n, err), "xml parses");
    xmlx::FormatOptions fo;
    std::string p = xmlx::pretty(n, fo);
    std::printf("--- xml pretty ---\n%s\n", p.c_str());
    CHECK(p.find("a=\"1\" b=\"2\"") != std::string::npos, "xml attributes sorted");
    CHECK(p.find("<item id=\"1\">one</item>") < p.find("<item id=\"2\">two</item>"),
          "xml siblings sorted");

    // entities + self closing + comments
    const char* src2 = "<a><!-- c --><b x=\"1\"/><c>&lt;hi&gt;</c></a>";
    xmlx::Node n2;
    CHECK(xmlx::parse(src2, n2, err), "xml with comment parses");
    CHECK(n2.children.size() == 2, "xml comment dropped");
    CHECK(n2.children[1].text == "<hi>", "xml entity decoded");
}

// The whole point of the tool: inserting a field must not shift everything.
static void testNoLineShift() {
    const char* a = R"({"a":1,"b":2,"d":4})";
    const char* b = R"({"d":4,"a":1,"c":3,"b":2})";
    sdiff::Result r = diffDocs(a, b);
    std::printf("json key diff: same=%d added=%d removed=%d changed=%d\n", r.same, r.added, r.removed,
                r.changed);
    CHECK(r.same == 3, "key alignment: 3 unchanged");
    CHECK(r.added == 1, "key alignment: 1 added");
    CHECK(r.removed == 0, "key alignment: 0 removed");
    CHECK(r.changed == 0, "key alignment: no false changes");

    const char* c = R"({"a":1,"b":99,"d":4})";
    sdiff::Result r2 = diffDocs(a, c);
    CHECK(r2.changed == 1 && r2.same == 2 && r2.added == 0 && r2.removed == 0,
          "value change reported as changed");
}

// Inserting an array element must produce one "added", not a cascade.
static void testArrayInsert() {
    const char* a = R"({"items":[{"sku":"A","qty":1},{"sku":"B","qty":2}]})";
    const char* b = R"({"items":[{"sku":"A","qty":1},{"sku":"C","qty":5},{"sku":"B","qty":2}]})";
    sdiff::Result r = diffDocs(a, b);
    std::printf("array insert: same=%d added=%d removed=%d changed=%d\n", r.same, r.added, r.removed,
                r.changed);
    CHECK(r.same == 4, "array insert: 4 unchanged leaves");
    CHECK(r.added == 2, "array insert: 2 added leaves (sku+qty)");
    CHECK(r.removed == 0 && r.changed == 0, "array insert: nothing else touched");

    // reordering only
    const char* c = R"({"items":[{"sku":"B","qty":2},{"sku":"A","qty":1}]})";
    sdiff::Result r2 = diffDocs(a, c);
    CHECK(r2.added == 0 && r2.removed == 0 && r2.changed == 0 && r2.same == 4,
          "array reorder is not a difference");

    // modifying one element in place
    const char* d = R"({"items":[{"sku":"A","qty":9},{"sku":"B","qty":2}]})";
    sdiff::Result r3 = diffDocs(a, d);
    std::printf("array modify: same=%d added=%d removed=%d changed=%d\n", r3.same, r3.added,
                r3.removed, r3.changed);
    CHECK(r3.changed == 1 && r3.added == 0 && r3.removed == 0, "array modify: single change");
}

static void testXmlDiff() {
    const char* a = "<root><user id=\"1\">An</user><user id=\"2\">Binh</user></root>";
    const char* b = "<root><user id=\"1\">An</user><user id=\"3\">Chi</user><user id=\"2\">Binh</user></root>";
    sdiff::Result r = diffDocs(a, b);
    std::printf("xml insert: same=%d added=%d removed=%d changed=%d\n", r.same, r.added, r.removed,
                r.changed);
    CHECK(r.added == 2, "xml insert: 2 added rows (attr+text)");
    CHECK(r.removed == 0 && r.changed == 0, "xml insert: no cascade");
    CHECK(r.same == 4, "xml insert: rest unchanged");

    // attribute reorder is not a difference
    const char* c = "<root><user id=\"1\" role=\"x\">An</user></root>";
    const char* d = "<root><user role=\"x\" id=\"1\">An</user></root>";
    sdiff::Result r2 = diffDocs(c, d);
    CHECK(r2.changed == 0 && r2.added == 0 && r2.removed == 0, "xml attr order ignored");
}

static void testTextDiff() {
    std::vector<std::string> a = {"alpha", "beta", "gamma", "delta"};
    std::vector<std::string> b = {"alpha", "inserted", "beta", "gamma", "delta"};
    diff::Options o;
    diff::Result r = diff::alignByLine(a, b, o);
    std::printf("text-diff insert: same=%d added=%d removed=%d changed=%d\n", r.same, r.added,
                r.removed, r.changed);
    CHECK(r.same == 4 && r.added == 1 && r.removed == 0 && r.changed == 0, "text diff: insertion");

    std::vector<std::string> c = {"alpha", "BETA", "gamma", "delta"};
    diff::Result r2 = diff::alignByLine(a, c, o);
    CHECK(r2.same == 3 && r2.changed == 1 && r2.added == 0 && r2.removed == 0, "text diff: change");

    diff::Options oi;
    oi.ignoreCase = true;
    diff::Result r3 = diff::alignByLine(a, c, oi);
    CHECK(r3.same == 4 && r3.changed == 0, "text diff: ignore case");

    std::vector<std::string> e;
    diff::Result r4 = diff::alignByLine(e, a, o);
    CHECK(r4.added == 4 && r4.same == 0, "text diff: empty left");

    // large / disjoint inputs must not hang or blow up
    std::vector<std::string> big1, big2;
    for (int i = 0; i < 400; ++i) {
        big1.push_back("left line " + std::to_string(i));
        big2.push_back("right line " + std::to_string(i));
    }
    diff::Result r5 = diff::alignByLine(big1, big2, o);
    CHECK(r5.rows.size() >= 400, "text diff: disjoint large input handled");
}

static void testBomAndErrors() {
    std::string withBom = "\xEF\xBB\xBF{\"a\":1}";
    cmp::Doc d = cmp::build(withBom, cmp::Options{});
    CHECK(d.format == cmp::Format::Json, "BOM tolerated");

    cmp::Options forced;
    forced.forced = 1;
    cmp::Doc bad = cmp::build("hello world", forced);
    CHECK(bad.format == cmp::Format::Text, "bad json falls back to text");
    CHECK(!bad.warning.empty(), "warning reported");

    // deep nesting should not crash
    std::string deep;
    for (int i = 0; i < 300; ++i) deep += "[";
    for (int i = 0; i < 300; ++i) deep += "]";
    cmp::Doc dd = cmp::build(deep, cmp::Options{});
    CHECK(dd.format == cmp::Format::Json, "deep nesting parses");
}

int main() {
    testJson();
    testXmlPretty();
    testNoLineShift();
    testArrayInsert();
    testXmlDiff();
    testTextDiff();
    testBomAndErrors();
    std::printf("\n%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
