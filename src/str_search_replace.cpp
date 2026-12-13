// src/str_search_replace.cpp
//
// Literal text search, count, replacement, erasure, and extraction.

#include "str_internal.hpp"

#include <keel/algo.h>
#include <keel/arena.h>
#include <keel/array.h>
#include <keel/core.h>
#include <keel/memory.h>
#include <keel/ref.h>
#include <keel/string.h>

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
    auto countOne = [&](keel::StringRef ss) -> keel::f64 {
        keel::usize n = 0u;
        keel::for_each(pats, [&](const keel::String &pp) {
            if (pp.empty()) {
                return;
            }
            keel::usize pos = 0u;
            while (pos <= ss.size()) {
                const keel::usize rel = ss.substr(pos, ss.size() - pos).find(pp.as_ref());
                if (rel == keel::kInvalidIndex) {
                    break;
                }
                ++n;
                pos += rel + pp.size();
            }
        });
        return keel::as<keel::f64>(n);
    };
    if (s.isCell()) {
        const keel::usize r = keel::as<keel::usize>(s.dims().rows());
        const keel::usize c = keel::as<keel::usize>(s.dims().cols());
        auto out = Value::matrix(r, c, ValueType::DOUBLE, mr);
        keel::f64 *od = out.doubleDataMut();
        for (keel::usize i = 0u; i < s.numel(); ++i) {
            od[i] = countOne(s.cellAt(i).asStringRef());
        }
        return out;
    }
    if (s.isString() && !s.isScalar()) {
        const keel::usize r = keel::as<keel::usize>(s.dims().rows());
        const keel::usize c = keel::as<keel::usize>(s.dims().cols());
        auto out = Value::matrix(r, c, ValueType::DOUBLE, mr);
        keel::f64 *od = out.doubleDataMut();
        for (keel::usize i = 0u; i < s.numel(); ++i) {
            od[i] = countOne(s.stringElemRef(i));
        }
        return out;
    }
    return Value::scalar(countOne(s.asStringRef()), mr);
}

Value count(const Value &s, const Value &pat, keel::ArrayRef<Value> opts, keel::Allocator *mr)
{
    keel::unused(opts);
    return count(s, pat, mr);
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

Value findstr(const Value &s1, const Value &s2, keel::Allocator *mr)
{
    return (s1.numel() < s2.numel()) ? strfind(s2, s1, mr) : strfind(s1, s2, mr);
}

Value strrep(const Value &s, const Value &oldPat, const Value &newPat, keel::Allocator *mr)
{
    const bool sc = s.isCell();
    const bool oc = oldPat.isCell();
    const bool nc = newPat.isCell();
    if (!sc && !oc && !nc) {
        const keel::String r = strrepOne(s.asStringRef(), oldPat.asStringRef(), newPat.asStringRef());
        return s.isString() ? Value::stringScalar(r, mr) : Value::fromString(r, mr);
    }

    const keel::usize ns = sc ? s.numel() : 1u;
    const keel::usize no = oc ? oldPat.numel() : 1u;
    const keel::usize nn = nc ? newPat.numel() : 1u;
    keel::usize n = 1u;
    const keel::usize sizes[3] = {ns, no, nn};
    keel::for_each(sizes, 3u, [&](keel::usize v) {
        if (v == 1u) {
            return;
        }
        if (n == 1u) {
            n = v;
        } else if (v != n) {
            throw Error("strrep: nonscalar arguments must match in size",
                        0, 0, "strrep", "", "numkit:strrep:cellSize");
        }
    });
    keel::usize rr = 1u;
    keel::usize cc = 1u;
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

    const keel::StringRef ss0 = sc ? keel::StringRef{} : s.asStringRef();
    const keel::StringRef os0 = oc ? keel::StringRef{} : oldPat.asStringRef();
    const keel::StringRef ns0 = nc ? keel::StringRef{} : newPat.asStringRef();

    auto out = Value::cell(rr, cc, mr);
    for (keel::usize i = 0u; i < n; ++i) {
        const keel::StringRef si = sc ? s.cellAt(ns == 1u ? 0u : i).asStringRef() : ss0;
        const keel::StringRef oi = oc ? oldPat.cellAt(no == 1u ? 0u : i).asStringRef() : os0;
        const keel::StringRef ni = nc ? newPat.cellAt(nn == 1u ? 0u : i).asStringRef() : ns0;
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
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    keel::Array<keel::StringRef> hits(scratch.allocator());
    findAllLiteral(s.asStringRef(), pat.asStringRef(), hits);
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
