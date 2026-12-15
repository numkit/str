// modules/str/tests/cpp_api_test.cpp
//
// Engine-free C++20 Value library and LitePluginContext tests for <numkit/str.hpp>.

#include <numkit/str.hpp>
#include <numkit/sys/lite_context.hpp>
#include <numkit/value/error.hpp>
#include <numkit/value/cell_ops.hpp>
#include <numkit/value/string_ops.hpp>
#include <numkit/value/struct_ops.hpp>
#include <numkit/value/coercions.hpp>

#include <keel/array.h>
#include <keel/math.h>
#include <keel/ref.h>
#include <keel/string.h>

#include <gtest/gtest.h>

namespace str = numkit::str;
using numkit::Value;

TEST(StrCppApiTest, ComparisonsAndPredicates)
{
    const Value a = Value::fromString("Hello");
    const Value b = Value::fromString("hello");
    EXPECT_FALSE(str::strcmp(a, b).toBool());
    EXPECT_TRUE(str::strcmpi(a, b).toBool());
    EXPECT_TRUE(str::strncmp(Value::fromString("abcdef"), Value::fromString("abcxyz"), keel::usize{3u}).toBool());
    EXPECT_TRUE(str::strncmpi(Value::fromString("ABCdef"), Value::fromString("abcxyz"), keel::usize{3u}).toBool());

    EXPECT_TRUE(str::contains(a, Value::fromString("ELL"), true).toBool());
    EXPECT_TRUE(str::startsWith(a, Value::fromString("He")).toBool());
    EXPECT_TRUE(str::endsWith(a, Value::fromString("LO"), true).toBool());
    EXPECT_TRUE(str::matches(a, Value::fromString("Hello")).toBool());

    const Value letterMask = str::isletter(Value::fromString("a1b "));
    EXPECT_EQ(letterMask.numel(), 4u);
    EXPECT_EQ(letterMask.logicalSpan().data()[0], 1u);
    EXPECT_EQ(letterMask.logicalSpan().data()[1], 0u);
    EXPECT_EQ(letterMask.logicalSpan().data()[2], 1u);
    EXPECT_EQ(letterMask.logicalSpan().data()[3], 0u);

    const Value spaceMask = str::isspace(Value::fromString("a \t"));
    EXPECT_EQ(spaceMask.logicalSpan().data()[0], 0u);
    EXPECT_EQ(spaceMask.logicalSpan().data()[1], 1u);
    EXPECT_EQ(spaceMask.logicalSpan().data()[2], 1u);

    const Value hexMask = str::isstrprop(Value::fromString("0fZ"), "xdigit");
    EXPECT_EQ(hexMask.logicalSpan().data()[0], 1u);
    EXPECT_EQ(hexMask.logicalSpan().data()[1], 1u);
    EXPECT_EQ(hexMask.logicalSpan().data()[2], 0u);

    EXPECT_TRUE(str::isstringscalar(numkit::strings::scalar("ok")).toBool());
    EXPECT_TRUE(str::isStringScalar(numkit::strings::scalar("ok")).toBool());
    EXPECT_FALSE(str::isstringscalar(Value::fromString("ok")).toBool());

    Value choices = numkit::cells::create(1u, 3u);
    numkit::cells::atMut(choices, 0u) = Value::fromString("linear");
    numkit::cells::atMut(choices, 1u) = Value::fromString("cubic");
    numkit::cells::atMut(choices, 2u) = Value::fromString("spline");
    EXPECT_EQ(str::validatestring(Value::fromString("cub"), choices).asStringRef(), "cubic");
    EXPECT_EQ(str::strmatch(Value::fromString("cub"), choices).toScalar(), 2.0);
}

TEST(StrCppApiTest, JoinSplitAndConstruction)
{
    Value parts[3] = {
        Value::fromString("alpha"),
        Value::fromString("-"),
        Value::fromString("beta"),
    };
    EXPECT_EQ(str::strcat(keel::ArrayRef<Value>(parts, 3u)).asStringRef(), "alpha-beta");
    EXPECT_EQ(str::append(keel::ArrayRef<Value>(parts, 3u)).asStringRef(), "alpha-beta");

    Value c = numkit::cells::create(1u, 3u);
    numkit::cells::atMut(c, 0u) = Value::fromString("one");
    numkit::cells::atMut(c, 1u) = Value::fromString("two");
    numkit::cells::atMut(c, 2u) = Value::fromString("three");
    EXPECT_EQ(str::strjoin(c, ", ").asStringRef(), "one, two, three");
    const Value joined = str::join(c, Value::fromString("|"));
    EXPECT_TRUE(joined.isCell());
    EXPECT_EQ(joined.numel(), 1u);
    EXPECT_EQ(numkit::cells::at(joined, 0u).asStringRef(), "one|two|three");

    const Value delim = Value::fromString(",");
    auto [splitParts, splitMatches] = str::strsplit<2u>(
        Value::fromString("a,,b,c"), keel::ArrayRef<Value>(&delim, 1u));
    EXPECT_EQ(splitParts.numel(), 3u);
    EXPECT_EQ(numkit::cells::at(splitParts, 1u).asStringRef(), "b");
    EXPECT_EQ(splitMatches.numel(), 2u);
    EXPECT_EQ(numkit::cells::at(splitMatches, 0u).asStringRef(), ",,");

    const Value sp = str::split(numkit::strings::scalar("a,,b"), numkit::strings::scalar(","));
    EXPECT_TRUE(sp.isString());
    EXPECT_EQ(sp.numel(), 3u);
    EXPECT_EQ(numkit::strings::elemRef(sp, 1u), "");

    const Value lines = str::splitlines(Value::fromString("l1\r\nl2\nl3"));
    EXPECT_EQ(lines.numel(), 3u);
    EXPECT_EQ(numkit::cells::at(lines, 1u).asStringRef(), "l2");

    auto [tok, rem] = str::strtok<2u>(Value::fromString("  hello world  "));
    EXPECT_EQ(tok.asStringRef(), "hello");
    EXPECT_EQ(rem.asStringRef(), " world  ");

    EXPECT_EQ(str::blanks(keel::usize{4u}).asStringRef(), "    ");
    EXPECT_EQ(str::newline().asStringRef(), "\n");

    const keel::usize dims[2] = {2u, 3u};
    const Value sa = str::stringsND(keel::ArrayRef<keel::usize>(dims, 2u));
    EXPECT_TRUE(sa.isString());
    EXPECT_EQ(sa.dims().rows(), 2u);
    EXPECT_EQ(sa.dims().cols(), 3u);
}

TEST(StrCppApiTest, EditingSearchAndExtraction)
{
    EXPECT_EQ(str::upper(Value::fromString("Abc")).asStringRef(), "ABC");
    EXPECT_EQ(str::lower(Value::fromString("AbC")).asStringRef(), "abc");
    EXPECT_EQ(str::strtrim(Value::fromString("  hi \n")).asStringRef(), "hi");
    EXPECT_EQ(str::deblank(Value::fromString("  hi  ")).asStringRef(), "  hi");
    EXPECT_EQ(str::strip(Value::fromString("__hi__"), Value::fromString("left"), Value::fromString("_")).asStringRef(), "hi__");
    EXPECT_EQ(str::pad(Value::fromString("42"), keel::usize{5u}, Value::fromString("left"), Value::fromString("0")).asStringRef(), "00042");
    EXPECT_EQ(str::reverse(Value::fromString("abc")).asStringRef(), "cba");
    EXPECT_DOUBLE_EQ(str::strlength(Value::fromString("hello")).toScalar(), 5.0);

    EXPECT_DOUBLE_EQ(str::count(Value::fromString("ababab"), Value::fromString("aba")).toScalar(), 1.0);
    const Value sf = str::strfind(Value::fromString("abababa"), Value::fromString("aba"));
    EXPECT_EQ(sf.numel(), 3u);
    EXPECT_DOUBLE_EQ(sf.data<keel::f64>()[0], 1.0);
    EXPECT_DOUBLE_EQ(sf.data<keel::f64>()[1], 3.0);
    EXPECT_DOUBLE_EQ(sf.data<keel::f64>()[2], 5.0);
    EXPECT_EQ(str::findstr(Value::fromString("ab"), Value::fromString("abab")).numel(), 2u);

    EXPECT_EQ(str::strrep(Value::fromString("foo bar foo"), Value::fromString("foo"), Value::fromString("baz")).asStringRef(), "baz bar baz");
    EXPECT_EQ(str::replace(numkit::strings::scalar("abc"), numkit::strings::scalar("b"), numkit::strings::scalar("X")).asStringRef(), "aXc");
    EXPECT_EQ(str::erase(Value::fromString("hello world"), Value::fromString("o")).asStringRef(), "hell wrld");
    EXPECT_EQ(str::extract(Value::fromString("x1x1"), Value::fromString("1")).numel(), 2u);

    EXPECT_EQ(str::extractAfter(Value::fromString("pre:post"), Value::fromString(":")).asStringRef(), "post");
    EXPECT_EQ(str::extractBefore(Value::fromString("pre:post"), Value::fromString(":")).asStringRef(), "pre");
    const Value eb = str::extractBetween(Value::fromString("[a] and [b]"), Value::fromString("["), Value::fromString("]"));
    EXPECT_EQ(eb.numel(), 2u);
    EXPECT_EQ(numkit::cells::at(eb, 0u).asStringRef(), "a");
    EXPECT_EQ(numkit::cells::at(eb, 1u).asStringRef(), "b");

    EXPECT_EQ(str::insertAfter(Value::fromString("ac"), Value::fromString("a"), Value::fromString("b")).asStringRef(), "abc");
    EXPECT_EQ(str::insertBefore(Value::fromString("ac"), Value::fromString("c"), Value::fromString("b")).asStringRef(), "abc");
    EXPECT_EQ(str::eraseBetween(Value::fromString("a[x]b"), Value::fromString("["), Value::fromString("]"), true).asStringRef(), "ab");
    EXPECT_EQ(str::replaceBetween(Value::fromString("a[x]b"), Value::fromString("["), Value::fromString("]"), Value::fromString("Y")).asStringRef(), "a[Y]b");
}

TEST(StrCppApiTest, FormattingAndConversions)
{
    EXPECT_EQ(str::num2str(Value::scalar(3.14159), "%.2f").asStringRef(), "3.14");
    EXPECT_EQ(str::int2str(Value::scalar(3.6)).asStringRef(), "4");

    Value mat = Value::matrix(2u, 2u);
    mat.dataMut<keel::f64>()[0] = 1.0;
    mat.dataMut<keel::f64>()[1] = 3.0;
    mat.dataMut<keel::f64>()[2] = 2.0;
    mat.dataMut<keel::f64>()[3] = 4.0;
    EXPECT_EQ(str::mat2str(mat).asStringRef(), "[1 2;3 4]");

    const Value comp = str::compose(numkit::strings::scalar("%d:%d"), mat);
    EXPECT_TRUE(comp.isString());
    EXPECT_EQ(comp.dims().rows(), 2u);
    EXPECT_EQ(numkit::strings::elemRef(comp, 0u), "1:2");
    EXPECT_EQ(numkit::strings::elemRef(comp, 1u), "3:4");

    EXPECT_DOUBLE_EQ(str::str2double(Value::fromString("1,234.5")).toScalar(), 1234.5);
    const Value cz = str::str2double(Value::fromString("3 - 4i"));
    EXPECT_TRUE(cz.isComplex());
    EXPECT_DOUBLE_EQ(numkit::coerce::toComplex(cz).real(), 3.0);
    EXPECT_DOUBLE_EQ(numkit::coerce::toComplex(cz).imag(), -4.0);

    const Value s1 = str::convertCharsToStrings(Value::fromString("abc"));
    EXPECT_TRUE(s1.isString());
    const Value c1 = str::convertStringsToChars(s1);
    EXPECT_TRUE(c1.isChar());

    Value st = numkit::structs::create();
    numkit::structs::fieldMut(st, "name") = numkit::strings::scalar("nk");
    const Value stOut = str::convertContainedStringsToChars(st);
    EXPECT_TRUE(numkit::structs::field(stOut, "name").isChar());
    EXPECT_EQ(numkit::structs::field(stOut, "name").asStringRef(), "nk");

    EXPECT_EQ(str::makeValidName(Value::fromString("1st col")).asStringRef(), "x1st_col");
    auto [vn1, mod1] = str::makeValidName<2u>(Value::fromString("1st col"));
    EXPECT_EQ(vn1.asStringRef(), "x1st_col");
    EXPECT_TRUE(mod1.toBool());

    auto [vn2, mod2] = str::makeValidName<2u>(numkit::strings::scalar("valid_name"));
    EXPECT_EQ(numkit::strings::elemRef(vn2, 0u), "valid_name");
    EXPECT_FALSE(mod2.toBool());
}

TEST(StrCppApiTest, BaseAndHexConversions)
{
    EXPECT_EQ(str::dec2bin(Value::scalar(13.0), 6).asStringRef(), "001101");
    EXPECT_EQ(str::dec2hex(Value::scalar(255.0), 4).asStringRef(), "00FF");
    EXPECT_EQ(str::dec2base(Value::scalar(35.0), 36, 2).asStringRef(), "0Z");

    EXPECT_DOUBLE_EQ(str::bin2dec(Value::fromString("001101")).toScalar(), 13.0);
    EXPECT_DOUBLE_EQ(str::hex2dec(Value::fromString("00FF")).toScalar(), 255.0);
    EXPECT_DOUBLE_EQ(str::base2dec(Value::fromString("0Z"), 36).toScalar(), 35.0);

    const Value hx = str::num2hex(Value::scalar(1.0));
    EXPECT_EQ(hx.asStringRef(), "3ff0000000000000");
    EXPECT_DOUBLE_EQ(str::hex2num(hx).toScalar(), 1.0);
}

TEST(StrCppApiTest, RegexEngine)
{
    const Value text = Value::fromString("foo=12; bar=345");
    const Value pat = Value::fromString("(?<key>[a-z]+)=(?<val>\\d+)");

    auto [st, en, te, m, tok, names, sp] = str::regexp<7u>(text, pat);
    EXPECT_EQ(st.numel(), 2u);
    EXPECT_DOUBLE_EQ(st.data<keel::f64>()[0], 1.0);
    EXPECT_DOUBLE_EQ(en.data<keel::f64>()[0], 6.0);
    EXPECT_EQ(numkit::cells::at(m, 0u).asStringRef(), "foo=12");
    EXPECT_EQ(numkit::cells::at(m, 1u).asStringRef(), "bar=345");
    EXPECT_EQ(numkit::cells::at(numkit::cells::at(tok, 0u), 0u).asStringRef(), "foo");
    EXPECT_EQ(numkit::cells::at(numkit::cells::at(tok, 0u), 1u).asStringRef(), "12");
    EXPECT_EQ(numkit::cells::at(te, 0u).dims().rows(), 2u);
    EXPECT_EQ(names.dims().cols(), 2u);
    ASSERT_NE(numkit::structs::arrayElem(names, 1u).get("key"), nullptr);
    ASSERT_NE(numkit::structs::arrayElem(names, 1u).get("val"), nullptr);
    EXPECT_EQ(numkit::structs::arrayElem(names, 1u).get("key")->asStringRef(), "bar");
    EXPECT_EQ(numkit::structs::arrayElem(names, 1u).get("val")->asStringRef(), "345");
    EXPECT_EQ(sp.numel(), 3u);
    EXPECT_EQ(numkit::cells::at(sp, 1u).asStringRef(), "; ");

    const Value onceOpt = Value::fromString("once");
    const Value firstStart = str::regexp(Value::fromString("ABC123"), Value::fromString("[a-z]+\\d+"),
                                         keel::ArrayRef<Value>(&onceOpt, 1u));
    EXPECT_TRUE(firstStart.isEmpty());
    const Value ciStart = str::regexpi(Value::fromString("ABC123"), Value::fromString("[a-z]+\\d+"),
                                       keel::ArrayRef<Value>(&onceOpt, 1u));
    EXPECT_DOUBLE_EQ(ciStart.toScalar(), 1.0);

    const Value rep = str::regexprep(
        Value::fromString("a=1 b=2"),
        Value::fromString("(?<k>[a-z])=(\\d)"),
        Value::fromString("$<k>:$2"));
    EXPECT_EQ(rep.asStringRef(), "a:1 b:2");

    const Value icOpt = Value::fromString("ignorecase");
    const Value repCi = str::regexprep(
        Value::fromString("Hello world"),
        Value::fromString("hello"),
        Value::fromString("hi"),
        keel::ArrayRef<Value>(&icOpt, 1u));
    EXPECT_EQ(repCi.asStringRef(), "hi world");

    EXPECT_EQ(str::regexptranslate("escape", "a.b*c?").asStringRef(), "a\\.b\\*c\\?");
    EXPECT_EQ(str::regexptranslate("wildcard", "*.m?").asStringRef(), ".*\\.m.");
    EXPECT_NO_THROW(str::regexValidate("(?<w>\\w+)"));
    EXPECT_TRUE(str::regexSearch("hello 42", "\\d+"));
    EXPECT_FALSE(str::regexSearch("hello", "\\d+"));
}

TEST(StrCppApiTest, LitePluginContextInstallAndInvoke)
{
    numkit::sys::LitePluginContext ctx;
    str::install(ctx);

    static constexpr const char *kExpectedBuiltins[] = {
        "sprintf", "sscanf", "convertContainedStringsToChars", "num2str", "int2str",
        "validatestring", "str2double", "string", "char", "strcmp", "strcmpi",
        "strmatch", "upper", "lower", "strtrim", "strsplit", "strcat", "strlength",
        "strrep", "contains", "startsWith", "endsWith", "extractafter", "extractbefore",
        "extractbetween", "erasebetween", "insertafter", "insertbefore", "replacebetween",
        "strncmp", "strncmpi", "strfind", "blanks", "newline", "strings", "compose",
        "strjust", "extract", "split", "join", "deblank", "mat2str", "strjoin",
        "strtok", "append", "count", "erase", "replace", "reverse", "splitlines",
        "pad", "strip", "matches", "convertCharsToStrings", "convertStringsToChars",
        "isstringscalar", "isStringScalar", "isstrprop", "isletter", "isspace",
        "extractAfter", "extractBefore", "extractBetween", "insertAfter", "insertBefore",
        "eraseBetween", "replaceBetween", "dec2bin", "dec2hex", "dec2base", "base2dec",
        "bin2dec", "hex2dec", "hex2num", "num2hex", "regexp", "regexpi", "regexprep",
        "regexptranslate", "setstr", "strvcat", "findstr", "makeValidName",
    };
    for (const char *name : kExpectedBuiltins) {
        EXPECT_TRUE(ctx.hasFunction("", name)) << "Missing builtin: " << name;
        EXPECT_TRUE(ctx.hasFunction("str", name)) << "Missing str builtin: " << name;
    }
    EXPECT_TRUE(ctx.hasFunction("lang", "makeValidName"));
    EXPECT_TRUE(ctx.hasFunction("matlab.lang", "makeValidName"));
    EXPECT_FALSE(ctx.hasFunction("", "rat"));
    EXPECT_FALSE(ctx.hasFunction("", "rats"));
    EXPECT_FALSE(ctx.hasFunction("", "str2num"));

    Value spArgs[2] = {Value::fromString("%s=%d"), Value::fromString("x")};
    Value spArgsFull[3] = {spArgs[0], spArgs[1], Value::scalar(7.0)};
    Value spOut;
    ctx.invoke("", "sprintf", keel::ArrayRef<Value>(spArgsFull, 3u), 1u, keel::MutArrayRef<Value>(&spOut, 1u));
    EXPECT_EQ(spOut.asStringRef(), "x=7");

    Value ssArgs[2] = {Value::fromString("10 20"), Value::fromString("%d")};
    Value ssOuts[2];
    ctx.invoke("", "sscanf", keel::ArrayRef<Value>(ssArgs, 2u), 2u, keel::MutArrayRef<Value>(ssOuts, 2u));
    EXPECT_EQ(ssOuts[0].numel(), 2u);
    EXPECT_DOUBLE_EQ(ssOuts[1].toScalar(), 2.0);

    Value rxArgs[2] = {Value::fromString("abc123"), Value::fromString("\\d+")};
    Value rxOuts[2];
    ctx.invoke("", "regexp", keel::ArrayRef<Value>(rxArgs, 2u), 2u, keel::MutArrayRef<Value>(rxOuts, 2u));
    EXPECT_DOUBLE_EQ(rxOuts[0].toScalar(), 4.0);
    EXPECT_DOUBLE_EQ(rxOuts[1].toScalar(), 6.0);

    const Value mvnArg = Value::fromString("1st col");
    for (const char *ns : {"", "str", "lang", "matlab.lang"}) {
        Value mvnOuts[2];
        ctx.invoke(ns, "makeValidName", keel::ArrayRef<Value>(&mvnArg, 1u), 2u,
                   keel::MutArrayRef<Value>(mvnOuts, 2u));
        EXPECT_EQ(mvnOuts[0].asStringRef(), "x1st_col");
        EXPECT_TRUE(mvnOuts[1].toBool());
    }
}
