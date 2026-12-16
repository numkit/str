// src/str_cmp_pred.cpp
//
// String comparisons, pattern predicates, character classification, and validation.

#include "str_internal.hpp"

#include <keel/algo.h>
#include <keel/arena.h>
#include <keel/array.h>
#include <keel/core.h>
#include <keel/format.h>
#include <keel/memory.h>
#include <keel/ref.h>
#include <keel/string.h>
#include <keel/utf8.h>

#include <numkit/value/argcheck.hpp>
#include <numkit/value/error.hpp>
#include <numkit/value/value.hpp>
#include <numkit/value/cell_ops.hpp>
#include <numkit/value/string_ops.hpp>

namespace numkit::str {

namespace {

template <class Pred>
Value strCmpElementwise(const Value &a, const Value &b, Pred cmp,
                        keel::StringRef fn, keel::Allocator *mr)
{
    auto isArr = [](const Value &v) {
        return v.isCell() || (v.isString() && !v.isScalar());
    };
    auto elemIsText = [](const Value &v, keel::usize idx) -> bool {
        return v.isCell() ? cells::at(v, idx).isText() : v.isString();
    };
    const bool ac = isArr(a);
    const bool bc = isArr(b);
    if (!ac && !bc) {
        if (!a.isText() || !b.isText()) {
            return Value::logicalScalar(false, mr);
        }
        return Value::logicalScalar(cmp(a.asStringRef(), b.asStringRef()), mr);
    }

    const keel::usize na = ac ? a.numel() : 1u;
    const keel::usize nb = bc ? b.numel() : 1u;
    keel::usize n = 1u;
    keel::usize rr = 1u;
    keel::usize cc = 1u;
    auto readDims = [](const Value &v, keel::usize &r, keel::usize &c) {
        r = keel::as<keel::usize>(v.dims().rows());
        c = keel::as<keel::usize>(v.dims().cols());
    };
    if (ac && bc) {
        if (na == nb) {
            n = na;
            readDims(a, rr, cc);
        } else if (na == 1u) {
            n = nb;
            readDims(b, rr, cc);
        } else if (nb == 1u) {
            n = na;
            readDims(a, rr, cc);
        } else {
            throw Error(keel::format("{}: cell array sizes must match", fn),
                        0, 0, fn, "", keel::format("numkit:{}:cellSize", fn));
        }
    } else if (ac) {
        n = na;
        readDims(a, rr, cc);
    } else {
        n = nb;
        readDims(b, rr, cc);
    }

    auto out = Value::matrixUninit(rr, cc, ValueType::LOGICAL, mr);
    auto *od = out.logicalSpanMut().data();
    if ((!ac && !a.isText()) || (!bc && !b.isText())) {
        if (n > 0u) {
            keel::mem_zero(od, n);
        }
        return out;
    }
    const keel::StringRef scalA = ac ? keel::StringRef{} : a.asStringRef();
    const keel::StringRef scalB = bc ? keel::StringRef{} : b.asStringRef();
    for (keel::usize i = 0u; i < n; ++i) {
        const keel::usize ia = (na == 1u) ? 0u : i;
        const keel::usize ib = (nb == 1u) ? 0u : i;
        if ((ac && !elemIsText(a, ia)) || (bc && !elemIsText(b, ib))) {
            od[i] = 0u;
            continue;
        }
        const keel::StringRef sa = !ac ? scalA
            : (a.isCell() ? cells::at(a, ia).asStringRef() : strings::elemRef(a, ia));
        const keel::StringRef sb = !bc ? scalB
            : (b.isCell() ? cells::at(b, ib).asStringRef() : strings::elemRef(b, ib));
        od[i] = cmp(sa, sb) ? 1u : 0u;
    }
    return out;
}

bool strnEq(keel::StringRef sa, keel::StringRef sb, keel::usize n)
{
    if (sa.size() >= n && sb.size() >= n) {
        return sa.substr(0u, n) == sb.substr(0u, n);
    }
    return sa == sb;
}

enum class StrPred { Contains, StartsWith, EndsWith };

bool strMatchAny(keel::StringRef srcRef,
                 keel::ArrayRef<keel::String> pats,
                 bool ignoreCase,
                 StrPred pred)
{
    return keel::any_of(pats, [&](const keel::String &patItem) {
        if (patItem.empty()) {
            return true;
        }
        const keel::StringRef pp = patItem.as_ref();
        switch (pred) {
        case StrPred::Contains:
            return ignoreCase ? srcRef.contains_ignore_ascii_case(pp) : srcRef.contains(pp);
        case StrPred::StartsWith:
            return ignoreCase ? srcRef.starts_with_ignore_ascii_case(pp) : srcRef.starts_with(pp);
        case StrPred::EndsWith:
            return ignoreCase ? srcRef.ends_with_ignore_ascii_case(pp) : srcRef.ends_with(pp);
        }
        return false;
    });
}

Value strPredicate(const Value &s,
                   const Value &pat,
                   bool ignoreCase,
                   StrPred pred,
                   keel::Allocator *mr)
{
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    keel::Array<keel::String> pats(scratch.allocator());
    detail::collectMatchPatterns(pat, pats);

    if (s.isCell() || (s.isString() && s.numel() != 1u)) {
        const keel::usize r = keel::as<keel::usize>(s.dims().rows());
        const keel::usize c = keel::as<keel::usize>(s.dims().cols());
        Value out = Value::matrixUninit(r, c, ValueType::LOGICAL, mr);
        keel::u8 *od = out.logicalSpanMut().data();
        for (keel::usize i = 0u; i < s.numel(); ++i) {
            const keel::StringRef el = s.isCell() ? cells::at(s, i).asStringRef() : strings::elemRef(s, i);
            od[i] = strMatchAny(el, pats.as_ref(), ignoreCase, pred) ? 1u : 0u;
        }
        return out;
    }
    return Value::logicalScalar(strMatchAny(s.asStringRef(), pats.as_ref(), ignoreCase, pred), mr);
}

bool parseIgnoreCaseOption(keel::ArrayRef<Value> opts, keel::StringRef fn)
{
    bool ignoreCase = false;
    const keel::StringRef kNames[] = {"IgnoreCase"};
    argcheck::forEachNvPair(opts, 0u,
                            keel::ArrayRef<keel::StringRef>(kNames, 1u),
                            fn, "unknownOption",
                            [&](keel::usize, const Value &val) {
                                ignoreCase = val.toBool();
                            });
    return ignoreCase;
}

} // namespace

Value strcmp(const Value &a, const Value &b, keel::Allocator *mr)
{
    return strCmpElementwise(a, b,
        [](keel::StringRef x, keel::StringRef y) { return x == y; },
        "strcmp", mr);
}

Value strcmpi(const Value &a, const Value &b, keel::Allocator *mr)
{
    return strCmpElementwise(a, b,
        [](keel::StringRef x, keel::StringRef y) {
            return x.equals_ignore_ascii_case(y);
        }, "strcmpi", mr);
}

Value strncmp(const Value &a, const Value &b, keel::usize n, keel::Allocator *mr)
{
    return strCmpElementwise(a, b,
        [n](keel::StringRef x, keel::StringRef y) { return strnEq(x, y, n); },
        "strncmp", mr);
}

Value strncmp(const Value &s1, const Value &s2, const Value &n, keel::Allocator *mr)
{
    return numkit::str::strncmp(s1, s2, argcheck::roundLength(n, 3, "n", "strncmp"), mr);
}

Value strncmpi(const Value &a, const Value &b, keel::usize n, keel::Allocator *mr)
{
    return strCmpElementwise(a, b,
        [n](keel::StringRef x, keel::StringRef y) {
            if (x.size() >= n && y.size() >= n) {
                return x.substr(0u, n).equals_ignore_ascii_case(y.substr(0u, n));
            }
            return x.equals_ignore_ascii_case(y);
        }, "strncmpi", mr);
}

Value strncmpi(const Value &s1, const Value &s2, const Value &n, keel::Allocator *mr)
{
    return numkit::str::strncmpi(s1, s2, argcheck::roundLength(n, 3, "n", "strncmpi"), mr);
}

Value strmatch(const Value &patVal, const Value &arr, const Value &mode, keel::Allocator *mr)
{
    const keel::String pat = patVal.toString();
    const bool exact = (mode.isText() && mode.toString() == "exact");
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    keel::Array<keel::f64> hits(scratch.allocator());
    if (arr.isCell() || arr.isString()) {
        for (keel::usize i = 0u; i < arr.numel(); ++i) {
            const keel::String s = arr.isCell() ? cells::at(arr, i).toString() : strings::elem(arr, i);
            const bool m = exact ? (s == pat) : s.as_ref().starts_with(pat);
            if (m) {
                hits.push_back(keel::as<keel::f64>(i + 1u));
            }
        }
    } else if (arr.isChar()) {
        const keel::usize R = arr.dims().rows();
        const keel::usize C = arr.dims().cols();
        const keel::ArrayRef<char> cd = arr.span<char>();
        for (keel::usize r = 0u; r < R; ++r) {
            keel::String s(scratch.allocator());
            s.reserve(C);
            for (keel::usize c = 0u; c < C; ++c) {
                s.push_back(cd[c * R + r]);
            }
            while (exact && !s.empty() && s.back() == ' ') {
                s.pop_back();
            }
            const bool m = exact ? (s == pat) : s.as_ref().starts_with(pat);
            if (m) {
                hits.push_back(keel::as<keel::f64>(r + 1u));
            }
        }
    }
    if (hits.empty()) {
        return Value::matrix(0u, 1u, ValueType::DOUBLE, mr);
    }
    auto out = Value::matrixUninit(hits.size(), 1u, ValueType::DOUBLE, mr);
    keel::copy_n(hits.data(), hits.size(), out.dataMut<keel::f64>());
    return out;
}

namespace {

Value matchesImpl(const Value &s, const Value &pat, bool ignoreCase, keel::Allocator *mr)
{
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    keel::Array<keel::String> pats(scratch.allocator());
    detail::collectMatchPatterns(pat, pats);
    auto matchOne = [&](keel::StringRef el) -> bool {
        return keel::any_of(pats, [&](const keel::String &pp) {
            return ignoreCase ? el.equals_ignore_ascii_case(pp.as_ref()) : (el == pp.as_ref());
        });
    };
    if (s.isCell() || (s.isString() && !s.isScalar())) {
        const keel::usize r = keel::as<keel::usize>(s.dims().rows());
        const keel::usize c = keel::as<keel::usize>(s.dims().cols());
        Value out = Value::matrix(r, c, ValueType::LOGICAL, mr);
        keel::u8 *od = out.logicalSpanMut().data();
        for (keel::usize i = 0u; i < s.numel(); ++i) {
            if (s.isString() && strings::isMissing(s, i)) {
                od[i] = 0u;
                continue;
            }
            od[i] = matchOne(s.isCell() ? cells::at(s, i).asStringRef() : strings::elemRef(s, i)) ? 1u : 0u;
        }
        return out;
    }
    if (s.isString() && strings::isMissing(s, 0u)) {
        return Value::logicalScalar(false, mr);
    }
    return Value::logicalScalar(matchOne(s.asStringRef()), mr);
}

} // namespace

Value matches(const Value &s, const Value &pat, keel::Allocator *mr)
{
    return matchesImpl(s, pat, false, mr);
}

Value matches(const Value &s, const Value &pat, keel::ArrayRef<Value> opts, keel::Allocator *mr)
{
    return matchesImpl(s, pat, parseIgnoreCaseOption(opts, "matches"), mr);
}

Value contains(const Value &s, const Value &pat, keel::Allocator *mr)
{
    return strPredicate(s, pat, false, StrPred::Contains, mr);
}

Value contains(const Value &s, const Value &pat, bool ignoreCase, keel::Allocator *mr)
{
    return strPredicate(s, pat, ignoreCase, StrPred::Contains, mr);
}

Value contains(const Value &s, const Value &pat, keel::ArrayRef<Value> opts, keel::Allocator *mr)
{
    return strPredicate(s, pat, parseIgnoreCaseOption(opts, "contains"), StrPred::Contains, mr);
}

Value startsWith(const Value &s, const Value &prefix, keel::Allocator *mr)
{
    return strPredicate(s, prefix, false, StrPred::StartsWith, mr);
}

Value startsWith(const Value &s, const Value &prefix, bool ignoreCase, keel::Allocator *mr)
{
    return strPredicate(s, prefix, ignoreCase, StrPred::StartsWith, mr);
}

Value startsWith(const Value &s, const Value &prefix, keel::ArrayRef<Value> opts, keel::Allocator *mr)
{
    return strPredicate(s, prefix, parseIgnoreCaseOption(opts, "startsWith"), StrPred::StartsWith, mr);
}

Value endsWith(const Value &s, const Value &suffix, keel::Allocator *mr)
{
    return strPredicate(s, suffix, false, StrPred::EndsWith, mr);
}

Value endsWith(const Value &s, const Value &suffix, bool ignoreCase, keel::Allocator *mr)
{
    return strPredicate(s, suffix, ignoreCase, StrPred::EndsWith, mr);
}

Value endsWith(const Value &s, const Value &suffix, keel::ArrayRef<Value> opts, keel::Allocator *mr)
{
    return strPredicate(s, suffix, parseIgnoreCaseOption(opts, "endsWith"), StrPred::EndsWith, mr);
}

} // namespace numkit::str
