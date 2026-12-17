// src/str_between.cpp
//
// Anchor-based substring extraction, insertion, erasure, and replacement.

#include "str_internal.hpp"

#include <keel/algo.h>
#include <keel/arena.h>
#include <keel/array.h>
#include <keel/core.h>
#include <keel/math.h>
#include <keel/memory.h>
#include <keel/ref.h>
#include <keel/string.h>

#include <numkit/value/argcheck.hpp>
#include <numkit/value/value.hpp>
#include <numkit/value/cell_ops.hpp>
#include <numkit/value/string_ops.hpp>

namespace numkit::str {

namespace {

struct PosRange {
    keel::usize begin;
    keel::usize end;
    bool found;
};

PosRange resolvePos(keel::StringRef s, const Value &p, bool allowZero = false, bool allowEndPlusOne = false)
{
    if (p.isText()) {
        const keel::StringRef pat = p.asStringRef();
        if (pat.empty()) {
            return {0u, 0u, false};
        }
        const keel::usize pos = s.find(pat);
        if (pos == keel::kInvalidIndex) {
            return {0u, 0u, false};
        }
        return {pos, pos + pat.size(), true};
    }
    const keel::f64 dv = p.toScalar();
    if (!keel::is_finite(dv) || dv != keel::trunc(dv)) {
        throw Error("Position index must be a positive integer", 0, 0, "str", "", "numkit:str:badIndex");
    }
    const auto p1 = keel::as<keel::i64>(dv);
    const keel::i64 minP = allowZero ? 0 : 1;
    const keel::i64 maxP = keel::as<keel::i64>(s.size()) + (allowEndPlusOne ? 1 : 0);
    if (p1 < minP || p1 > maxP) {
        throw Error("Position index exceeds text length", 0, 0, "str", "", "numkit:str:indexOutOfBounds");
    }
    if (p1 == 0) {
        return {0u, 0u, true};
    }
    return {keel::as<keel::usize>(p1 - 1), keel::as<keel::usize>(p1), true};
}

Value strLikeOf(const Value &s, keel::StringRef out, keel::Allocator *mr)
{
    if (s.isString()) return strings::scalar(out, mr);
    return out.empty() ? Value::matrix(0u, 0u, ValueType::CHAR, mr) : Value::fromString(out, mr);
}

struct BetweenMatch {
    keel::usize openBegin;
    keel::usize openEnd;
    keel::usize closeBegin;
    keel::usize closeEnd;
};

keel::Array<BetweenMatch> findAllBetweenPairs(keel::StringRef ss,
                                              const Value &start,
                                              const Value &end,
                                              keel::Allocator *alloc)
{
    keel::Array<BetweenMatch> matches(alloc);
    if (!start.isText() && !end.isText()) {
        const auto s1 = keel::as<keel::i64>(start.toScalar());
        const auto e1 = keel::as<keel::i64>(end.toScalar());
        if (s1 < 1 || e1 < 1 || s1 > keel::as<keel::i64>(ss.size()) || e1 > keel::as<keel::i64>(ss.size())) {
            throw Error("Between numeric bounds out of range", 0, 0, "extractBetween", "", "numkit:between:oob");
        }
        if (s1 > e1) {
            throw Error("Start position must be less than or equal to end position",
                        0, 0, "extractBetween", "", "numkit:between:startGtEnd");
        }
        const keel::usize s0 = keel::as<keel::usize>(s1 - 1);
        const keel::usize e0 = keel::as<keel::usize>(e1);
        matches.push_back({s0, s0 + 1u, e0 - 1u, e0});
        return matches;
    }
    if (!start.isText() || !end.isText()) {
        const auto rs = resolvePos(ss, start);
        if (!rs.found) {
            return matches;
        }
        const keel::StringRef tail = ss.substr(rs.end, ss.size() - rs.end);
        const auto re = resolvePos(tail, end);
        if (!re.found) {
            return matches;
        }
        matches.push_back({rs.begin, rs.end, rs.end + re.begin, rs.end + re.end});
        return matches;
    }

    const keel::StringRef sp = start.asStringRef();
    const keel::StringRef ep = end.asStringRef();
    if (sp.empty() || ep.empty()) {
        return matches;
    }

    keel::usize cursor = 0u;
    while (cursor < ss.size()) {
        const keel::usize relS = ss.substr(cursor, ss.size() - cursor).find(sp);
        if (relS == keel::kInvalidIndex) {
            break;
        }
        const keel::usize sPos = cursor + relS;
        const keel::usize innerBeg = sPos + sp.size();
        const keel::usize relE = ss.substr(innerBeg, ss.size() - innerBeg).find(ep);
        if (relE == keel::kInvalidIndex) {
            break;
        }
        const keel::usize ePos = innerBeg + relE;
        matches.push_back({sPos, innerBeg, ePos, ePos + ep.size()});
        cursor = ePos + ep.size();
    }
    return matches;
}

bool parseBetweenBoundaries(keel::ArrayRef<Value> opts, keel::usize baseArity, keel::StringRef fn)
{
    if (opts.empty()) {
        return false;
    }
    if (opts.size() != 2u) {
        if (opts.size() > 2u) {
            argcheck::checkNargin(baseArity + opts.size(), baseArity, baseArity + 2u, fn);
        }
        argcheck::checkNargin(baseArity + opts.size(), baseArity, baseArity, fn);
    }
    keel::discard(argcheck::expectedChoice(opts[0], {"boundaries"},
                                           keel::as<keel::i32>(baseArity + 1u), "Name", fn));
    const keel::usize b = argcheck::expectedChoice(
        opts[1], {"inclusive", "exclusive"},
        keel::as<keel::i32>(baseArity + 2u), "Boundaries", fn);
    return b == 0u;
}

} // namespace

Value extractAfter(const Value &s, const Value &p, keel::Allocator *mr)
{
    auto op = [&](keel::StringRef ss) -> keel::String {
        const auto r = resolvePos(ss, p, false, false);
        return r.found ? keel::String::from(ss.substr(r.end, ss.size() - r.end)) : keel::String();
    };
    return detail::mapStringPreserveClass(s, op, mr);
}

Value extractBefore(const Value &s, const Value &p, keel::Allocator *mr)
{
    auto op = [&](keel::StringRef ss) -> keel::String {
        const auto r = resolvePos(ss, p, false, false);
        return r.found ? keel::String::from(ss.substr(0u, r.begin)) : keel::String();
    };
    return detail::mapStringPreserveClass(s, op, mr);
}

Value extractBetween(const Value &s, const Value &start, const Value &end, bool inclusive, keel::Allocator *mr)
{
    const keel::StringRef ss = s.asStringRef();
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    const auto matches = findAllBetweenPairs(ss, start, end, scratch.allocator());
    if (s.isString()) {
        if (matches.empty())
            return strings::array(0u, 0u, mr);
        if (matches.size() == 1u) {
            const auto &m = matches[0];
            const keel::usize beg = inclusive ? m.openBegin : m.openEnd;
            const keel::usize endIdx = inclusive ? m.closeEnd : m.closeBegin;
            return strings::scalar(ss.substr(beg, endIdx - beg), mr);
        }
        auto sa = strings::array(matches.size(), 1u, mr);
        for (keel::usize i = 0u; i < matches.size(); ++i) {
            const auto &m = matches[i];
            const keel::usize beg = inclusive ? m.openBegin : m.openEnd;
            const keel::usize endIdx = inclusive ? m.closeEnd : m.closeBegin;
            strings::elemSet(sa, i, ss.substr(beg, endIdx - beg));
        }
        return sa;
    }
    auto c = cells::create(matches.size(), 1u, mr);
    for (keel::usize i = 0u; i < matches.size(); ++i) {
        const auto &m = matches[i];
        const keel::usize beg = inclusive ? m.openBegin : m.openEnd;
        const keel::usize endIdx = inclusive ? m.closeEnd : m.closeBegin;
        cells::atMut(c, i) = strLikeOf(s, ss.substr(beg, endIdx - beg), mr);
    }
    return c;
}

Value extractBetween(const Value &s, const Value &start, const Value &end, keel::Allocator *mr)
{
    const bool numDefaultInc = !start.isText() && !end.isText();
    return extractBetween(s, start, end, numDefaultInc, mr);
}

Value extractBetween(const Value &s, const Value &start, const Value &end,
                     keel::ArrayRef<Value> opts, keel::Allocator *mr)
{
    const bool inc = opts.empty()
        ? (!start.isText() && !end.isText())
        : parseBetweenBoundaries(opts, 3u, "extractBetween");
    return extractBetween(s, start, end, inc, mr);
}

Value insertAfter(const Value &s, const Value &p, const Value &newText, keel::Allocator *mr)
{
    const keel::StringRef nt = newText.asStringRef();
    auto op = [&](keel::StringRef ss) -> keel::String {
        if (p.isText()) {
            const keel::StringRef pat = p.asStringRef();
            if (pat.empty()) return keel::String::from(ss);
            keel::String out;
            out.reserve(ss.size());
            keel::usize pos = 0u;
            while (pos <= ss.size()) {
                const keel::usize rel = ss.substr(pos).find(pat);
                if (rel == keel::kInvalidIndex) {
                    out.append(ss.substr(pos));
                    break;
                }
                const keel::usize endPos = pos + rel + pat.size();
                out.append(ss.substr(pos, rel + pat.size()));
                out.append(nt);
                pos = endPos;
            }
            return out;
        }
        const auto r = resolvePos(ss, p, true, false);
        if (!r.found) return keel::String::from(ss);
        keel::String out;
        out.reserve(ss.size() + nt.size());
        out.append(ss.substr(0u, r.end));
        out.append(nt);
        out.append(ss.substr(r.end, ss.size() - r.end));
        return out;
    };
    return detail::mapStringPreserveClass(s, op, mr);
}

Value insertBefore(const Value &s, const Value &p, const Value &newText, keel::Allocator *mr)
{
    const keel::StringRef nt = newText.asStringRef();
    auto op = [&](keel::StringRef ss) -> keel::String {
        if (p.isText()) {
            const keel::StringRef pat = p.asStringRef();
            if (pat.empty()) return keel::String::from(ss);
            keel::String out;
            out.reserve(ss.size());
            keel::usize pos = 0u;
            while (pos <= ss.size()) {
                const keel::usize rel = ss.substr(pos).find(pat);
                if (rel == keel::kInvalidIndex) {
                    out.append(ss.substr(pos));
                    break;
                }
                out.append(ss.substr(pos, rel));
                out.append(nt);
                out.append(pat);
                pos += rel + pat.size();
            }
            return out;
        }
        const auto r = resolvePos(ss, p, false, true);
        if (!r.found) return keel::String::from(ss);
        keel::String out;
        out.reserve(ss.size() + nt.size());
        out.append(ss.substr(0u, r.begin));
        out.append(nt);
        out.append(ss.substr(r.begin, ss.size() - r.begin));
        return out;
    };
    return detail::mapStringPreserveClass(s, op, mr);
}

Value eraseBetween(const Value &s, const Value &start, const Value &end, bool inclusive, keel::Allocator *mr)
{
    const keel::StringRef ss = s.asStringRef();
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    const auto matches = findAllBetweenPairs(ss, start, end, scratch.allocator());
    if (matches.empty()) {
        return s;
    }
    keel::String out;
    out.reserve(ss.size());
    keel::usize cursor = 0u;
    keel::for_each(matches, [&](const BetweenMatch &m) {
        const keel::usize keepUntil = inclusive ? m.openBegin : m.openEnd;
        const keel::usize resumeAt = inclusive ? m.closeEnd : m.closeBegin;
        out.append(ss.substr(cursor, keepUntil - cursor));
        cursor = resumeAt;
    });
    out.append(ss.substr(cursor, ss.size() - cursor));
    return strLikeOf(s, out.as_ref(), mr);
}

Value eraseBetween(const Value &s, const Value &start, const Value &end, keel::Allocator *mr)
{
    return eraseBetween(s, start, end, !start.isText() && !end.isText(), mr);
}

Value eraseBetween(const Value &s, const Value &start, const Value &end,
                   keel::ArrayRef<Value> opts, keel::Allocator *mr)
{
    const bool inc = opts.empty()
        ? (!start.isText() && !end.isText())
        : parseBetweenBoundaries(opts, 3u, "eraseBetween");
    return eraseBetween(s, start, end, inc, mr);
}

Value replaceBetween(const Value &s, const Value &start, const Value &end,
                     const Value &newText, bool inclusive, keel::Allocator *mr)
{
    const keel::StringRef ss = s.asStringRef();
    const keel::StringRef nt = newText.asStringRef();
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    const auto matches = findAllBetweenPairs(ss, start, end, scratch.allocator());
    if (matches.empty()) {
        return s;
    }
    keel::String out;
    out.reserve(ss.size());
    keel::usize cursor = 0u;
    keel::for_each(matches, [&](const BetweenMatch &m) {
        const keel::usize keepUntil = inclusive ? m.openBegin : m.openEnd;
        const keel::usize resumeAt = inclusive ? m.closeEnd : m.closeBegin;
        out.append(ss.substr(cursor, keepUntil - cursor));
        out.append(nt);
        cursor = resumeAt;
    });
    out.append(ss.substr(cursor, ss.size() - cursor));
    return strLikeOf(s, out.as_ref(), mr);
}

Value replaceBetween(const Value &s, const Value &start, const Value &end,
                     const Value &newText, keel::Allocator *mr)
{
    return replaceBetween(s, start, end, newText, !start.isText() && !end.isText(), mr);
}

Value replaceBetween(const Value &s, const Value &start, const Value &end,
                     const Value &newText, keel::ArrayRef<Value> opts, keel::Allocator *mr)
{
    const bool inc = opts.empty()
        ? (!start.isText() && !end.isText())
        : parseBetweenBoundaries(opts, 4u, "replaceBetween");
    return replaceBetween(s, start, end, newText, inc, mr);
}

} // namespace numkit::str
