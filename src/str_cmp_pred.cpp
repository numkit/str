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

namespace numkit::str {

namespace {

template <class Pred>
Value strCmpElementwise(const Value &a, const Value &b, Pred cmp,
                        const char *fn, keel::Allocator *mr)
{
    auto isArr = [](const Value &v) {
        return v.isCell() || (v.isString() && !v.isScalar());
    };
    auto elemIsText = [](const Value &v, keel::usize idx) -> bool {
        return v.isCell() ? v.cellAt(idx).isText() : v.isString();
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
    auto *od = out.logicalDataMut();
    if ((!ac && !a.isText()) || (!bc && !b.isText())) {
        if (n > 0u) {
            keel::mem_zero(od, n);
        }
        return out;
    }
    const keel::StringRef scalA = ac ? keel::StringRef{} : a.asStringRef();
    const keel::StringRef scalB = bc ? keel::StringRef{} : b.asStringRef();
    detail::forEachIndex(n, [&](keel::usize i) {
        const keel::usize ia = (na == 1u) ? 0u : i;
        const keel::usize ib = (nb == 1u) ? 0u : i;
        if ((ac && !elemIsText(a, ia)) || (bc && !elemIsText(b, ib))) {
            od[i] = 0u;
            return;
        }
        const keel::StringRef sa = !ac ? scalA
            : (a.isCell() ? a.cellAt(ia).asStringRef() : a.stringElemRef(ia));
        const keel::StringRef sb = !bc ? scalB
            : (b.isCell() ? b.cellAt(ib).asStringRef() : b.stringElemRef(ib));
        od[i] = cmp(sa, sb) ? 1u : 0u;
    });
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
        keel::u8 *od = out.logicalDataMut();
        detail::forEachIndex(s.numel(), [&](keel::usize i) {
            const keel::StringRef el = s.isCell() ? s.cellAt(i).asStringRef() : s.stringElemRef(i);
            od[i] = strMatchAny(el, pats.as_ref(), ignoreCase, pred) ? 1u : 0u;
        });
        return out;
    }
    return Value::logicalScalar(strMatchAny(s.asStringRef(), pats.as_ref(), ignoreCase, pred), mr);
}

bool parseIgnoreCaseOption(keel::ArrayRef<Value> opts)
{
    bool ignoreCase = false;
    if (opts.size() < 2u) {
        return false;
    }
    detail::forEachIndex(opts.size() - 1u, [&](keel::usize i) {
        if (!opts[i].isText()) {
            return;
        }
        keel::String k = opts[i].toString();
        k.to_ascii_lower_in_place();
        if (k == "ignorecase") {
            ignoreCase = opts[i + 1u].toBool();
        }
    });
    return ignoreCase;
}

template <typename PredFn>
Value applyCharPred(const Value &s, PredFn pred, keel::Allocator *mr)
{
    if (s.isChar()) {
        const keel::StringRef str = s.asStringRef();
        const keel::usize n = str.size();
        auto r = Value::forDimsUninit(s.dims(), ValueType::LOGICAL, mr);
        keel::u8 *rd = r.logicalDataMut();
        const keel::usize count = keel::min(n, r.numel());
        detail::forEachIndex(count, [&](keel::usize i) {
            rd[i] = pred(str[i]) ? 1u : 0u;
        });
        return r;
    }
    if (s.isString()) {
        if (s.numel() == 1u) {
            const keel::StringRef str = s.asStringRef();
            auto r = Value::matrixUninit(1u, str.size(), ValueType::LOGICAL, mr);
            keel::u8 *rd = r.logicalDataMut();
            detail::forEachIndex(str.size(), [&](keel::usize i) {
                rd[i] = pred(str[i]) ? 1u : 0u;
            });
            return r;
        }
        throw Error("char-predicate: string-array form not supported",
                    0, 0, "isstrprop", "", "numkit:isstrprop:stringArray");
    }
    throw Error("char-predicate: input must be char or string",
                0, 0, "isstrprop", "", "numkit:isstrprop:type");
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
        detail::forEachIndex(arr.numel(), [&](keel::usize i) {
            const keel::String s = arr.isCell() ? arr.cellAt(i).toString() : arr.stringElem(i);
            const bool m = exact ? (s == pat) : s.as_ref().starts_with(pat);
            if (m) {
                hits.push_back(keel::as<keel::f64>(i + 1u));
            }
        });
    } else if (arr.isChar()) {
        const keel::usize R = arr.dims().rows();
        const keel::usize C = arr.dims().cols();
        const char *cd = arr.charData();
        detail::forEachIndex(R, [&](keel::usize r) {
            keel::String s(scratch.allocator());
            s.reserve(C);
            detail::forEachIndex(C, [&](keel::usize c) {
                s.push_back(cd[c * R + r]);
            });
            detail::whileLoop([&]() { return exact && !s.empty() && s.back() == ' '; },
                              [&]() { s.pop_back(); });
            const bool m = exact ? (s == pat) : s.as_ref().starts_with(pat);
            if (m) {
                hits.push_back(keel::as<keel::f64>(r + 1u));
            }
        });
    }
    if (hits.empty()) {
        return Value::matrix(0u, 0u, ValueType::DOUBLE, mr);
    }
    auto out = Value::matrixUninit(hits.size(), 1u, ValueType::DOUBLE, mr);
    keel::copy_n(hits.data(), hits.size(), out.doubleDataMut());
    return out;
}

Value matches(const Value &s, const Value &pat, keel::Allocator *mr)
{
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    keel::Array<keel::String> pats(scratch.allocator());
    detail::collectMatchPatterns(pat, pats);
    auto matchOne = [&](keel::StringRef el) -> bool {
        return keel::any_of(pats, [&](const keel::String &pp) {
            return el == pp.as_ref();
        });
    };
    if (s.isCell() || (s.isString() && !s.isScalar())) {
        const keel::usize r = keel::as<keel::usize>(s.dims().rows());
        const keel::usize c = keel::as<keel::usize>(s.dims().cols());
        Value out = Value::matrix(r, c, ValueType::LOGICAL, mr);
        keel::u8 *od = out.logicalDataMut();
        detail::forEachIndex(s.numel(), [&](keel::usize i) {
            od[i] = matchOne(s.isCell() ? s.cellAt(i).asStringRef() : s.stringElemRef(i)) ? 1u : 0u;
        });
        return out;
    }
    return Value::logicalScalar(matchOne(s.asStringRef()), mr);
}

Value matches(const Value &s, const Value &pat, keel::ArrayRef<Value> opts, keel::Allocator *mr)
{
    if (!parseIgnoreCaseOption(opts)) {
        return matches(s, pat, mr);
    }
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    keel::Array<keel::String> pats(scratch.allocator());
    detail::collectMatchPatterns(pat, pats);
    auto matchOne = [&](keel::StringRef el) -> bool {
        return keel::any_of(pats, [&](const keel::String &pp) {
            return el.equals_ignore_ascii_case(pp.as_ref());
        });
    };
    if (s.isCell() || (s.isString() && !s.isScalar())) {
        const keel::usize r = keel::as<keel::usize>(s.dims().rows());
        const keel::usize c = keel::as<keel::usize>(s.dims().cols());
        Value out = Value::matrix(r, c, ValueType::LOGICAL, mr);
        keel::u8 *od = out.logicalDataMut();
        detail::forEachIndex(s.numel(), [&](keel::usize i) {
            od[i] = matchOne(s.isCell() ? s.cellAt(i).asStringRef() : s.stringElemRef(i)) ? 1u : 0u;
        });
        return out;
    }
    return Value::logicalScalar(matchOne(s.asStringRef()), mr);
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
    return strPredicate(s, pat, parseIgnoreCaseOption(opts), StrPred::Contains, mr);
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
    return strPredicate(s, prefix, parseIgnoreCaseOption(opts), StrPred::StartsWith, mr);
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
    return strPredicate(s, suffix, parseIgnoreCaseOption(opts), StrPred::EndsWith, mr);
}

Value isletter(const Value &s, keel::Allocator *mr)
{
    return applyCharPred(s, keel::is_ascii_alpha, mr);
}

Value isspace(const Value &s, keel::Allocator *mr)
{
    return applyCharPred(s, keel::is_ascii_space, mr);
}

Value isstrprop(const Value &s, const Value &category, keel::Allocator *mr)
{
    if (!category.isText()) {
        throw Error("isstrprop: category must be a string",
                    0, 0, "isstrprop", "", "numkit:isstrprop:cat");
    }
    const keel::StringRef cat = category.asStringRef();
    if (cat.equals_ignore_ascii_case("alpha")) return applyCharPred(s, keel::is_ascii_alpha, mr);
    if (cat.equals_ignore_ascii_case("digit")) return applyCharPred(s, keel::is_ascii_digit, mr);
    if (cat.equals_ignore_ascii_case("alphanum")) return applyCharPred(s, keel::is_ascii_alnum, mr);
    if (cat.equals_ignore_ascii_case("lower")) return applyCharPred(s, keel::is_ascii_lower, mr);
    if (cat.equals_ignore_ascii_case("upper")) return applyCharPred(s, keel::is_ascii_upper, mr);
    if (cat.equals_ignore_ascii_case("punct")) return applyCharPred(s, keel::is_ascii_punct, mr);
    if (cat.equals_ignore_ascii_case("space") || cat.equals_ignore_ascii_case("wspace")) {
        return applyCharPred(s, keel::is_ascii_space, mr);
    }
    if (cat.equals_ignore_ascii_case("xdigit")) return applyCharPred(s, keel::is_ascii_hex_digit, mr);
    if (cat.equals_ignore_ascii_case("cntrl")) return applyCharPred(s, keel::is_ascii_cntrl, mr);
    if (cat.equals_ignore_ascii_case("graphic")) return applyCharPred(s, keel::is_ascii_graph, mr);
    if (cat.equals_ignore_ascii_case("print")) return applyCharPred(s, keel::is_ascii_print, mr);
    keel::String catLow = keel::String::from(cat);
    catLow.to_ascii_lower_in_place();
    throw Error(keel::format("isstrprop: unknown category '{}'", catLow.as_ref()),
                0, 0, "isstrprop", "", "numkit:isstrprop:badCat");
}

Value isstrprop(const Value &s, keel::StringRef category, keel::Allocator *mr)
{
    return isstrprop(s, Value::fromString(category, mr), mr);
}

Value isstringscalar(const Value &x, keel::Allocator *mr)
{
    return Value::logicalScalar(x.isString() && x.numel() == 1u, mr);
}

Value validatestring(const Value &str, const Value &valid, keel::Allocator *mr)
{
    const keel::StringRef sRef = str.asStringRef();
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    keel::Array<keel::StringRef> cands(scratch.allocator());
    if (valid.isCell() || valid.isString()) {
        keel::for_each(valid.cellDataVec(), [&](const Value &e) {
            cands.push_back(e.asStringRef());
        });
    } else if (valid.isChar()) {
        cands.push_back(valid.asStringRef());
    } else {
        throw Error("validatestring: second argument must be a cell array of "
                    "char vectors or a string array",
                    0, 0, "validatestring", "", "numkit:validatestring:badList");
    }

    keel::usize exactHit = keel::kInvalidIndex;
    detail::forEachIndex(cands.size(), [&](keel::usize i) {
        if (exactHit == keel::kInvalidIndex && cands[i].equals_ignore_ascii_case(sRef)) {
            exactHit = i;
        }
    });
    if (exactHit != keel::kInvalidIndex) {
        return Value::fromString(cands[exactHit], mr);
    }

    keel::Array<keel::StringRef> pre(scratch.allocator());
    keel::for_each(cands, [&](keel::StringRef c) {
        if (c.size() >= sRef.size() && c.substr(0u, sRef.size()).equals_ignore_ascii_case(sRef)) {
            pre.push_back(c);
        }
    });
    if (pre.empty()) {
        throw Error(keel::format("validatestring: '{}' did not match any valid string", sRef),
                    0, 0, "validatestring", "", "numkit:validatestring:unrecognized");
    }
    if (pre.size() == 1u) {
        return Value::fromString(pre[0], mr);
    }

    keel::StringRef shortest = pre[0];
    keel::for_each(pre, [&](keel::StringRef p) {
        if (p.size() < shortest.size()) {
            shortest = p;
        }
    });
    const bool prefixOfAll = keel::all_of(pre, [&](keel::StringRef p) {
        return p.size() >= shortest.size() &&
               p.substr(0u, shortest.size()).equals_ignore_ascii_case(shortest);
    });
    if (prefixOfAll) {
        return Value::fromString(shortest, mr);
    }
    throw Error(keel::format("validatestring: '{}' matches multiple valid strings", sRef),
                0, 0, "validatestring", "", "numkit:validatestring:ambiguous");
}

Value validatestring(const Value &str, const Value &validStrings,
                     keel::ArrayRef<Value> opts, keel::Allocator *mr)
{
    argcheck::checkNargin(2u + opts.size(), 2u, 5u, "validatestring");
    return validatestring(str, validStrings, mr);
}

} // namespace numkit::str
