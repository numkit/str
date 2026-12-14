// src/str_search_replace.cpp
//
// Literal text search, count, replacement, erasure, and extraction.

#include "str_internal.hpp"

#include <keel/algo.h>
#include <keel/arena.h>
#include <keel/array.h>
#include <keel/core.h>
#include <keel/format.h>
#include <keel/memory.h>
#include <keel/ref.h>
#include <keel/string.h>

#include <numkit/value/argcheck.hpp>
#include <numkit/value/error.hpp>
#include <numkit/value/value.hpp>

namespace numkit::str {

namespace {

keel::String strrepOne(keel::StringRef r0, keel::StringRef op, keel::StringRef np)
{
    if (op.empty()) {
        return keel::String::from(r0);
    }
    keel::String out;
    out.reserve(r0.size());
    keel::usize pos = 0u;
    while (pos <= r0.size()) {
        const keel::usize rel = r0.substr(pos, r0.size() - pos).find(op);
        if (rel == keel::kInvalidIndex) {
            out.append(r0.substr(pos, r0.size() - pos));
            break;
        }
        out.append(r0.substr(pos, rel));
        out.append(np);
        pos += rel + op.size();
    }
    return out;
}

void findAllLiteral(keel::StringRef hay, keel::StringRef needle,
                    keel::Array<keel::StringRef> &out)
{
    if (needle.empty()) {
        return;
    }
    keel::usize pos = 0u;
    while (pos <= hay.size()) {
        const keel::usize rel = hay.substr(pos, hay.size() - pos).find(needle);
        if (rel == keel::kInvalidIndex) {
            break;
        }
        out.push_back(needle);
        pos += rel + needle.size();
    }
}

} // namespace

Value count(const Value &s, const Value &pat, keel::Allocator *mr)
{
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    keel::Array<keel::String> pats(scratch.allocator());
    detail::collectMatchPatterns(pat, pats);
    auto countOne = [&](keel::StringRef ss, bool ignoreCase) -> keel::f64 {
        keel::usize n = 0u;
        keel::for_each(pats, [&](const keel::String &pp) {
            if (pp.empty()) {
                n += ss.size() + 1u;
                return;
            }
            keel::usize pos = 0u;
            while (pos + pp.size() <= ss.size()) {
                const bool hit = ignoreCase
                    ? ss.substr(pos, pp.size()).equals_ignore_ascii_case(pp.as_ref())
                    : (ss.substr(pos, pp.size()) == pp.as_ref());
                if (hit) {
                    ++n;
                    pos += pp.size();
                } else {
                    ++pos;
                }
            }
        });
        return keel::as<keel::f64>(n);
    };
    auto evalCount = [&](bool ignoreCase) -> Value {
        if (s.isCell()) {
            const keel::usize r = keel::as<keel::usize>(s.dims().rows());
            const keel::usize c = keel::as<keel::usize>(s.dims().cols());
            auto out = Value::matrix(r, c, ValueType::DOUBLE, mr);
            keel::f64 *od = out.doubleDataMut();
            for (keel::usize i = 0u; i < s.numel(); ++i)
                od[i] = countOne(s.cellAt(i).asStringRef(), ignoreCase);
            return out;
        }
        if (s.isString() && !s.isScalar()) {
            const keel::usize r = keel::as<keel::usize>(s.dims().rows());
            const keel::usize c = keel::as<keel::usize>(s.dims().cols());
            auto out = Value::matrix(r, c, ValueType::DOUBLE, mr);
            keel::f64 *od = out.doubleDataMut();
            for (keel::usize i = 0u; i < s.numel(); ++i)
                od[i] = s.stringIsMissing(i) ? keel::Limits<keel::f64>::quiet_nan()
                                             : countOne(s.stringElemRef(i), ignoreCase);
            return out;
        }
        if (s.isString() && s.stringIsMissing(0u))
            return Value::scalar(keel::Limits<keel::f64>::quiet_nan(), mr);
        return Value::scalar(countOne(s.asStringRef(), ignoreCase), mr);
    };
    return evalCount(false);
}

Value count(const Value &s, const Value &pat, keel::ArrayRef<Value> opts, keel::Allocator *mr)
{
    bool ignoreCase = false;
    if (!opts.empty()) {
        argcheck::ArgParser parser(opts, "count", 3u);
        parser.forEachRawNvPair([&](keel::StringRef name, const Value &val) {
            if (name.equals_ignore_ascii_case("ignorecase")) {
                ignoreCase = !val.isEmpty() && val.toScalar() != 0.0;
            } else {
                throw Error(keel::format("count: unsupported option '{}'", name),
                            0, 0, "count", "", "numkit:count:badOpt");
            }
        });
    }
    if (!ignoreCase)
        return count(s, pat, mr);
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    keel::Array<keel::String> pats(scratch.allocator());
    detail::collectMatchPatterns(pat, pats);
    auto countOneIc = [&](keel::StringRef ss) -> keel::f64 {
        keel::usize n = 0u;
        keel::for_each(pats, [&](const keel::String &pp) {
            if (pp.empty()) {
                n += ss.size() + 1u;
                return;
            }
            keel::usize pos = 0u;
            while (pos + pp.size() <= ss.size()) {
                if (ss.substr(pos, pp.size()).equals_ignore_ascii_case(pp.as_ref())) {
                    ++n;
                    pos += pp.size();
                } else {
                    ++pos;
                }
            }
        });
        return keel::as<keel::f64>(n);
    };
    if (s.isCell()) {
        auto out = Value::matrix(s.dims().rows(), s.dims().cols(), ValueType::DOUBLE, mr);
        keel::f64 *od = out.doubleDataMut();
        for (keel::usize i = 0u; i < s.numel(); ++i) od[i] = countOneIc(s.cellAt(i).asStringRef());
        return out;
    }
    if (s.isString() && !s.isScalar()) {
        auto out = Value::matrix(s.dims().rows(), s.dims().cols(), ValueType::DOUBLE, mr);
        keel::f64 *od = out.doubleDataMut();
        for (keel::usize i = 0u; i < s.numel(); ++i) od[i] = countOneIc(s.stringElemRef(i));
        return out;
    }
    return Value::scalar(countOneIc(s.asStringRef()), mr);
}

Value strfind(const Value &s, const Value &pat, keel::Allocator *mr)
{
    const keel::StringRef pp = pat.asStringRef();
    if (s.isCell() || (s.isString() && !s.isScalar())) {
        const keel::usize r = keel::as<keel::usize>(s.dims().rows());
        const keel::usize c = keel::as<keel::usize>(s.dims().cols());
        Value out = Value::cell(r, c, mr);
        for (keel::usize i = 0u; i < s.numel(); ++i) {
            out.cellAt(i) = detail::strfindOne(
                s.isCell() ? s.cellAt(i).asStringRef() : s.stringElemRef(i), pp, mr);
        }
        return out;
    }
    return detail::strfindOne(s.asStringRef(), pp, mr);
}

Value strfind(const Value &s, const Value &pat, keel::ArrayRef<Value> opts, keel::Allocator *mr)
{
    bool forceCell = false;
    argcheck::ArgParser parser(opts, "strfind", 3u);
    parser.forEachRawNvPair([&](keel::StringRef name, const Value &val) {
        if (name.equals_ignore_ascii_case("forcecelloutput")) {
            forceCell = !val.isEmpty() && val.toScalar() != 0.0;
        } else {
            throw Error(keel::format("strfind: unsupported option '{}'", name),
                        0, 0, "strfind", "", "numkit:strfind:badOpt");
        }
    });
    Value res = strfind(s, pat, mr);
    if (forceCell && !res.isCell()) {
        Value c = Value::cell(1u, 1u, mr);
        c.cellAt(0u) = keel::move(res);
        return c;
    }
    return res;
}

Value findstr(const Value &s1, const Value &s2, keel::Allocator *mr)
{
    auto checkVec = [](const Value &v) {
        if (v.isChar() && !v.isEmpty() && (v.dims().ndim() > 2 || v.dims().rows() > 1u))
            throw Error("findstr: inputs must be character row vectors",
                        0, 0, "findstr", "", "numkit:findstr:notCharVector");
    };
    checkVec(s1);
    checkVec(s2);
    return (s1.numel() < s2.numel()) ? strfind(s2, s1, mr) : strfind(s1, s2, mr);
}

Value strrep(const Value &s, const Value &oldPat, const Value &newPat, keel::Allocator *mr)
{
    auto isArr = [](const Value &v) { return v.isCell() || (v.isString() && !v.isScalar()); };
    const bool sc = isArr(s);
    const bool oc = isArr(oldPat);
    const bool nc = isArr(newPat);
    const bool anyStr = s.isString() || oldPat.isString() || newPat.isString();
    if (!sc && !oc && !nc) {
        if (s.isString() && s.stringIsMissing(0u)) return s;
        const keel::String r = strrepOne(s.asStringRef(), oldPat.asStringRef(), newPat.asStringRef());
        return anyStr ? Value::stringScalar(r, mr) : Value::fromString(r, mr);
    }

    const keel::usize ns = sc ? s.numel() : 1u;
    const keel::usize no = oc ? oldPat.numel() : 1u;
    const keel::usize nn = nc ? newPat.numel() : 1u;
    keel::usize n = 1u;
    const keel::usize sizes[3] = {ns, no, nn};
    keel::for_each(sizes, 3u, [&](keel::usize v) {
        if (v == 1u) return;
        if (n == 1u) n = v;
        else if (v != n) {
            throw Error("strrep: nonscalar arguments must match in size",
                        0, 0, "strrep", "", "numkit:strrep:cellSize");
        }
    });
    keel::usize rr = 1u, cc = 1u;
    auto assignDims = [&](const Value &v) {
        rr = keel::as<keel::usize>(v.dims().rows());
        cc = keel::as<keel::usize>(v.dims().cols());
    };
    if (sc && ns == n && n != 1u) assignDims(s);
    else if (oc && no == n && n != 1u) assignDims(oldPat);
    else if (nc && nn == n && n != 1u) assignDims(newPat);
    else if (sc) assignDims(s);
    else if (oc) assignDims(oldPat);
    else assignDims(newPat);

    auto getElemRef = [](const Value &v, bool isA, keel::usize i, bool &isMissing) -> keel::StringRef {
        if (!isA) {
            if (v.isString() && v.stringIsMissing(0u)) { isMissing = true; return {}; }
            return v.asStringRef();
        }
        if (v.isCell()) return v.cellAt(i).asStringRef();
        if (v.stringIsMissing(i)) { isMissing = true; return {}; }
        return v.stringElemRef(i);
    };

    if (anyStr) {
        Value out = Value::stringArray(rr, cc, mr);
        for (keel::usize i = 0u; i < n; ++i) {
            bool miss = false;
            const keel::StringRef si = getElemRef(s, sc, ns == 1u ? 0u : i, miss);
            const keel::StringRef oi = getElemRef(oldPat, oc, no == 1u ? 0u : i, miss);
            const keel::StringRef ni = getElemRef(newPat, nc, nn == 1u ? 0u : i, miss);
            if (miss) out.stringSetMissing(i);
            else out.stringElemSet(i, strrepOne(si, oi, ni));
        }
        return out;
    }
    auto out = Value::cell(rr, cc, mr);
    for (keel::usize i = 0u; i < n; ++i) {
        bool miss = false;
        const keel::StringRef si = getElemRef(s, sc, ns == 1u ? 0u : i, miss);
        const keel::StringRef oi = getElemRef(oldPat, oc, no == 1u ? 0u : i, miss);
        const keel::StringRef ni = getElemRef(newPat, nc, nn == 1u ? 0u : i, miss);
        out.cellAt(i) = Value::fromString(strrepOne(si, oi, ni), mr);
    }
    return out;
}

Value replace(const Value &s, const Value &oldPat, const Value &newPat, keel::Allocator *mr)
{
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    keel::Array<keel::String> olds(scratch.allocator());
    keel::Array<keel::String> news(scratch.allocator());
    detail::collectMatchPatterns(oldPat, olds);
    detail::collectMatchPatterns(newPat, news);
    if (news.size() != 1u && news.size() != olds.size()) {
        throw Error("replace: NEW must be a scalar text or match the number of OLD patterns",
                    0, 0, "replace", "", "numkit:replace:sizeMismatch");
    }

    auto op = [&](keel::StringRef ss) -> keel::String {
        keel::String out;
        out.reserve(ss.size());
        keel::usize i = 0u;
        while (i < ss.size()) {
            bool matched = false;
            for (keel::usize k = 0u; k < olds.size(); ++k) {
                const keel::StringRef o = olds[k].as_ref();
                if (!o.empty() && i + o.size() <= ss.size() && ss.substr(i, o.size()) == o) {
                    out.append(((news.size() == 1u) ? news[0] : news[k]).as_ref());
                    i += o.size();
                    matched = true;
                    break;
                }
            }
            if (!matched) {
                out.push_back(ss[i]);
                ++i;
            }
        }
        return out;
    };
    return detail::mapStringPreserveClass(s, op, mr);
}

Value erase(const Value &s, const Value &pat, keel::Allocator *mr)
{
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    keel::Array<keel::String> pats(scratch.allocator());
    detail::collectMatchPatterns(pat, pats);
    auto op = [&](keel::StringRef r0) -> keel::String {
        keel::String cur = keel::String::from(r0);
        keel::for_each(pats, [&](const keel::String &pp) {
            if (pp.empty()) {
                return;
            }
            const keel::StringRef curRef = cur.as_ref();
            if (curRef.find(pp.as_ref()) == keel::kInvalidIndex) {
                return;
            }
            keel::String next;
            next.reserve(cur.size());
            keel::usize pos = 0u;
            while (pos <= curRef.size()) {
                const keel::usize rel = curRef.substr(pos, curRef.size() - pos).find(pp.as_ref());
                if (rel == keel::kInvalidIndex) {
                    next.append(curRef.substr(pos, curRef.size() - pos));
                    break;
                }
                next.append(curRef.substr(pos, rel));
                pos += rel + pp.size();
            }
            cur = keel::move(next);
        });
        return cur;
    };
    return detail::mapStringPreserveClass(s, op, mr);
}

Value extract(const Value &s, const Value &pat, keel::Allocator *mr)
{
    if (pat.isNumeric()) {
        const keel::i64 pos64 = argcheck::expectedPositiveInteger(
            argcheck::expectedReal(pat, 2, "pos", "extract"), 2, "pos", "extract");
        const keel::usize pos = keel::as<keel::usize>(pos64);
        auto checkPos = [&](keel::usize len) {
            if (pos > len)
                throw Error("extract: position index exceeds text length",
                            0, 0, "extract", "", "numkit:extract:outOfBounds");
        };
        if (s.isString()) {
            Value res = Value::like(s, ValueType::STRING, mr);
            for (keel::usize i = 0u; i < s.numel(); ++i) {
                if (s.stringIsMissing(i)) {
                    res.stringSetMissing(i);
                    continue;
                }
                const keel::StringRef el = s.stringElemRef(i);
                checkPos(el.size());
                res.stringElemSet(i, el.substr(pos - 1u, 1u));
            }
            return res;
        }
        if (s.isChar()) {
            const keel::StringRef el = s.asStringRef();
            checkPos(el.size());
            Value c = Value::cell(1u, 1u, mr);
            c.cellAt(0u) = Value::fromString(el.substr(pos - 1u, 1u), mr);
            return c;
        }
        if (s.isCell()) {
            Value c = Value::like(s, ValueType::CELL, mr);
            for (keel::usize i = 0u; i < s.numel(); ++i) {
                const Value &el = s.cellAt(i);
                if (!el.isChar())
                    throw Error("extract: cell elements must be character vectors",
                                0, 0, "extract", "", "numkit:extract:badInput");
                const keel::StringRef sr = el.asStringRef();
                checkPos(sr.size());
                c.cellAt(i) = Value::fromString(sr.substr(pos - 1u, 1u), mr);
            }
            return c;
        }
        throw Error("extract: first input must be text",
                    0, 0, "extract", "", "numkit:extract:badInput");
    }

    keel::ArenaTemp scratch = keel::get_scratch(mr);
    keel::Array<keel::StringRef> hits(scratch.allocator());
    findAllLiteral(s.asStringRef(), pat.asStringRef(), hits);
    if (s.isString()) {
        Value out = Value::stringArray(hits.size(), hits.empty() ? 0u : 1u, mr);
        for (keel::usize i = 0u; i < hits.size(); ++i) {
            out.stringElemSet(i, hits[i]);
        }
        return out;
    }
    if (hits.empty()) {
        return Value::cell(0u, 0u, mr);
    }
    Value c = Value::cell(hits.size(), 1u, mr);
    for (keel::usize i = 0u; i < hits.size(); ++i) {
        c.cellAt(i) = Value::fromString(hits[i], mr);
    }
    return c;
}

} // namespace numkit::str
