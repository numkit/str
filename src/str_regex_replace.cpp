// src/str_regex_replace.cpp
//
// Regular expression replacement (regexprep), option parsing, and pattern translation.

#include "str_internal.hpp"
#include "str_regex_internal.hpp"

#include <keel/arena.h>
#include <keel/array.h>
#include <keel/core.h>
#include <keel/format.h>
#include <keel/math.h>
#include <keel/memory.h>
#include <keel/ref.h>
#include <keel/regex/regex.h>
#include <keel/string.h>

#include <numkit/value/error.hpp>
#include <numkit/value/value.hpp>
#include <numkit/value/cell_ops.hpp>
#include <numkit/value/string_ops.hpp>

namespace numkit::str {

namespace detail {

keel::regex::Regex compileMatlabRegex(keel::StringRef pat,
                                      const keel::regex::RegexOptions &opts,
                                      keel::StringRef fnName,
                                      keel::Allocator *alloc)
{
    auto res = keel::regex::Regex::compile(pat, opts, alloc);
    if (res.is_err()) {
        throw Error(keel::format("{}: invalid pattern — {}",
                                 fnName, keel::regex::error_message(res.error().code)),
                    0, 0, fnName, "", keel::format("numkit:{}:badPattern", fnName));
    }
    return keel::move(res.value());
}

void parseMatlabRegexOptions(keel::ArrayRef<Value> opts,
                             bool defaultIgnoreCase,
                             bool forReplace,
                             keel::StringRef fnName,
                             keel::Allocator *salloc,
                             MatlabRegexConfig &out)
{
    out.reOpts.ignore_case = defaultIgnoreCase;
    for (const Value &arg : opts) {
        if (forReplace && arg.isScalar() && !arg.isText() && !arg.isLogical()) {
            const keel::f64 d = arg.toScalar();
            if (!keel::is_finite(d) || d < 1.0 || d != keel::trunc(d)) {
                throw Error("regexprep: occurrence count must be a positive integer",
                            0, 0, fnName, "", "numkit:regexprep:badOption");
            }
            out.repOpts.nth_occurrence = keel::as<keel::usize>(d);
            out.repOpts.once = false;
            continue;
        }
        if (!arg.isText()) {
            throw Error(keel::format("{}: option must be a string", fnName),
                        0, 0, fnName, "", keel::format("numkit:{}:badOption", fnName));
        }
        const keel::String oOwned = arg.toString(salloc);
        const keel::StringRef o = oOwned.as_ref();
        if (o.equals_ignore_ascii_case("once")) {
            out.repOpts.once = true;
            out.repOpts.nth_occurrence = 0u;
        } else if (o.equals_ignore_ascii_case("all")) {
            out.repOpts.once = false;
            out.repOpts.nth_occurrence = 0u;
        } else if (o.equals_ignore_ascii_case("ignorecase")) {
            out.reOpts.ignore_case = true;
        } else if (o.equals_ignore_ascii_case("matchcase")) {
            out.reOpts.ignore_case = false;
        } else if (forReplace && o.equals_ignore_ascii_case("preservecase")) {
            out.repOpts.preserve_case = true;
            out.reOpts.ignore_case = true;
        } else if (o.equals_ignore_ascii_case("dotall")) {
            out.reOpts.dot_all = true;
        } else if (o.equals_ignore_ascii_case("dotexceptnewline")) {
            out.reOpts.dot_all = false;
        } else if (o.equals_ignore_ascii_case("lineanchors")) {
            out.reOpts.multiline = true;
        } else if (o.equals_ignore_ascii_case("stringanchors")) {
            out.reOpts.multiline = false;
        } else if (o.equals_ignore_ascii_case("freespacing")) {
            out.reOpts.free_spacing = true;
        } else if (o.equals_ignore_ascii_case("literalspacing")) {
            out.reOpts.free_spacing = false;
        } else if (o.equals_ignore_ascii_case("emptymatch")) {
            out.reOpts.no_empty_match = false;
        } else if (o.equals_ignore_ascii_case("noemptymatch")) {
            out.reOpts.no_empty_match = true;
        } else if (o.equals_ignore_ascii_case("warnings") || o.equals_ignore_ascii_case("nowarnings")) {
            // Accepted diagnostic flag; no runtime state change needed.
        } else if (!forReplace && o.equals_ignore_ascii_case("forcecelloutput")) {
            out.forceCellOutput = true;
        } else if (!forReplace && (o.equals_ignore_ascii_case("start")
                                || o.equals_ignore_ascii_case("end")
                                || o.equals_ignore_ascii_case("tokenextents")
                                || o.equals_ignore_ascii_case("match")
                                || o.equals_ignore_ascii_case("tokens")
                                || o.equals_ignore_ascii_case("names")
                                || o.equals_ignore_ascii_case("split"))) {
            out.outKeys.push_back(keel::String::from(o, salloc));
        } else {
            throw Error(keel::format("{}: unknown option '{}'", fnName, o),
                        0, 0, fnName, "", keel::format("numkit:{}:badOption", fnName));
        }
    }
}

} // namespace detail

namespace {

keel::String regexrepSeq(keel::StringRef text0,
                         keel::ArrayRef<keel::String> pats,
                         keel::ArrayRef<keel::String> reps,
                         const detail::MatlabRegexConfig &cfg,
                         keel::Allocator *alloc)
{
    keel::String text = keel::String::from(text0, alloc);
    for (keel::usize i = 0u; i < pats.size(); ++i) {
        const keel::StringRef rep = (reps.size() == 1u) ? reps[0].as_ref() : reps[i].as_ref();
        const keel::regex::Regex re = detail::compileMatlabRegex(pats[i].as_ref(), cfg.reOpts, "regexprep", alloc);
        text = re.replace(text.as_ref(), rep, cfg.repOpts, alloc);
    }
    return text;
}

Value allocStringLike(const Value &s, keel::Allocator *mr)
{
    const Dims &sd = s.dims();
    if (sd.ndim() >= 4) {
        keel::usize buf[Dims::kMaxRank];
        for (keel::i32 i = 0; i < sd.ndim(); ++i)
            buf[i] = sd.dim(i);
        return strings::arrayND(buf, sd.ndim(), mr);
    }
    if (sd.ndim() == 3)
        return strings::array3D(sd.rows(), sd.cols(), sd.pages(), mr);
    return strings::array(sd.rows(), sd.cols(), mr);
}

Value regexprepCore(const Value &s, const Value &pat, const Value &rep,
                    const detail::MatlabRegexConfig &cfg, keel::Allocator *mr)
{
    auto isStrLike = [](const Value &v) { return v.isText() || v.isCell(); };
    if (!isStrLike(s) || !isStrLike(pat) || !isStrLike(rep)) {
        throw Error("regexprep: s, pat, rep must be strings or cell arrays of strings",
                    0, 0, "regexprep", "", "numkit:regexprep:badArg");
    }

    keel::ArenaTemp scratch = keel::get_scratch(mr);
    keel::Allocator *salloc = scratch.allocator();
    keel::Array<keel::String> pats(salloc);
    keel::Array<keel::String> reps(salloc);
    auto collect = [salloc](const Value &v, keel::Array<keel::String> &out) {
        if (v.isCell()) {
            for (keel::usize i = 0u; i < v.numel(); ++i) {
                const auto sv = cells::at(v, i).toString(salloc);
                out.emplace_back(sv.as_ref(), salloc);
            }
        } else if (v.isString() && v.numel() != 1u) {
            for (keel::usize i = 0u; i < v.numel(); ++i)
                out.emplace_back(strings::elemRef(v, i), salloc);
        } else {
            const auto sv = v.toString(salloc);
            out.emplace_back(sv.as_ref(), salloc);
        }
    };
    collect(pat, pats);
    collect(rep, reps);
    if (reps.size() != 1u && reps.size() != pats.size()) {
        throw Error("regexprep: Multiple replace strings and patterns given "
                    "must have the same quantity.",
                    0, 0, "regexprep", "", "numkit:regexprep:repCount");
    }

    if (s.isString()) {
        Value out = allocStringLike(s, mr);
        for (keel::usize i = 0u; i < s.numel(); ++i) {
            if (strings::isMissing(s, i)) {
                strings::setMissing(out, i);
            } else {
                strings::elemSet(out, i, regexrepSeq(strings::elemRef(s, i), pats.as_ref(), reps.as_ref(), cfg, salloc));
            }
        }
        return out;
    }
    if (s.isCell()) {
        const keel::usize r = keel::as<keel::usize>(s.dims().rows());
        const keel::usize c = keel::as<keel::usize>(s.dims().cols());
        auto out = cells::create(r, c, mr);
        for (keel::usize i = 0u; i < s.numel(); ++i) {
            const keel::String res = regexrepSeq(cells::at(s, i).toString(salloc), pats.as_ref(), reps.as_ref(), cfg, salloc);
            cells::atMut(out, i) = detail::charOrEmpty0(res.as_ref(), mr);
        }
        return out;
    }
    const keel::String res = regexrepSeq(s.toString(salloc), pats.as_ref(), reps.as_ref(), cfg, salloc);
    return detail::charOrEmpty0(res.as_ref(), mr);
}

keel::String translateOne(keel::StringRef op, keel::StringRef s, keel::Allocator *alloc)
{
    if (op.equals_ignore_ascii_case("escape"))
        return keel::regex::escape(s, alloc);
    if (op.equals_ignore_ascii_case("wildcard"))
        return keel::regex::wildcard_to_regex(s, alloc);
    throw Error(keel::format("regexptranslate: unsupported op '{}' (supported: 'escape', 'wildcard')", op),
                0, 0, "regexptranslate", "", "numkit:regexptranslate:badOp");
}

} // namespace

Value regexprep(const Value &s, const Value &pat, const Value &rep,
                bool ignoreCase, bool once, keel::Allocator *mr)
{
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    detail::MatlabRegexConfig cfg(scratch.allocator());
    cfg.reOpts.ignore_case = ignoreCase;
    cfg.repOpts.once = once;
    return regexprepCore(s, pat, rep, cfg, mr);
}

Value regexprep(const Value &str, const Value &pat, const Value &rep,
                keel::ArrayRef<Value> opts, keel::Allocator *mr)
{
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    keel::Allocator *salloc = scratch.allocator();
    detail::MatlabRegexConfig cfg(salloc);
    detail::parseMatlabRegexOptions(opts, false, true, "regexprep", salloc, cfg);
    return regexprepCore(str, pat, rep, cfg, mr);
}

Value regexptranslate(keel::StringRef op, keel::StringRef s, keel::Allocator *mr)
{
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    const keel::String tr = translateOne(op, s, scratch.allocator());
    return detail::charOrEmpty0(tr.as_ref(), mr);
}

Value regexptranslate(keel::StringRef op, const Value &str, keel::Allocator *mr)
{
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    keel::Allocator *salloc = scratch.allocator();
    if (str.isString()) {
        if (str.numel() == 1u) {
            if (strings::isMissing(str, 0u)) {
                Value m = strings::scalar("", mr);
                strings::setMissing(m, 0u);
                return m;
            }
            const keel::String tr = translateOne(op, strings::elemRef(str, 0u), salloc);
            return strings::scalar(tr.as_ref(), mr);
        }
        Value out = allocStringLike(str, mr);
        for (keel::usize i = 0u; i < str.numel(); ++i) {
            if (strings::isMissing(str, i))
                strings::setMissing(out, i);
            else {
                const keel::String tr = translateOne(op, strings::elemRef(str, i), salloc);
                strings::elemSet(out, i, tr.as_ref());
            }
        }
        return out;
    }
    if (str.isCell()) {
        Value out = cells::create(str.dims().rows(), str.dims().cols(), mr);
        for (keel::usize i = 0u; i < str.numel(); ++i) {
            const Value &el = cells::at(str, i);
            if (!el.isText()) {
                throw Error("regexptranslate: cell elements must be text",
                            0, 0, "regexptranslate", "", "numkit:regexptranslate:badStr");
            }
            const keel::String sOwned = el.toString(salloc);
            const keel::String tr = translateOne(op, sOwned.as_ref(), salloc);
            cells::atMut(out, i) = detail::charOrEmpty0(tr.as_ref(), mr);
        }
        return out;
    }
    if (!str.isText()) {
        throw Error("regexptranslate: str must be a char or string",
                    0, 0, "regexptranslate", "", "numkit:regexptranslate:badStr");
    }
    const keel::String sOwned = str.toString(salloc);
    return regexptranslate(op, sOwned.as_ref(), mr);
}

Value regexptranslate(const Value &op, const Value &str, const Value &opt3, keel::Allocator *mr)
{
    keel::unused(opt3);
    if (!op.isText()) {
        throw Error("regexptranslate: op must be a char or string",
                    0, 0, "regexptranslate", "", "numkit:regexptranslate:badOp");
    }
    if (!str.isText() && !str.isCell()) {
        throw Error("regexptranslate: str must be a char, string, or cellstr",
                    0, 0, "regexptranslate", "", "numkit:regexptranslate:badStr");
    }
    return regexptranslate(op.toString().as_ref(), str, mr);
}

void regexValidate(keel::StringRef pattern, bool ignoreCase, keel::Allocator *mr)
{
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    keel::regex::RegexOptions opts;
    opts.ignore_case = ignoreCase;
    opts.dot_all = true;
    opts.no_empty_match = true;
    keel::discard(detail::compileMatlabRegex(pattern, opts, "regexp", scratch.allocator()));
}

} // namespace numkit::str
