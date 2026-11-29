// Original regex foundation: flags, locale facets, classes and diagnostics.
// UNSUPPORTED: c++98, c++03
#include <regex>
#include <cassert>
#include <cstring>
struct Fold : std::ctype<char> {
    Fold() : std::ctype<char>() {}
    char do_tolower(char c) const {
        if (c=='@') return 'a';
        if (c=='I') return '!';
        return std::ctype<char>::do_tolower(c);
    }
};
struct UppercaseTraits : std::regex_traits<char> {
    char translate_nocase(char c) const {
        return c>='a' && c<='z' ? char(c-'a'+'A') : c;
    }
};
struct CountingTraits : std::regex_traits<char> {
    static unsigned decimal, octal, hex;
    int value(char c, int radix) const {
        if (radix==10) ++decimal;
        if (radix==8) ++octal;
        if (radix==16) ++hex;
        return std::regex_traits<char>::value(c,radix);
    }
};
unsigned CountingTraits::decimal=0;
unsigned CountingTraits::octal=0;
unsigned CountingTraits::hex=0;
template<class C> void traits() {
    std::regex_traits<C> t;
    const C word[]={C('w')},blank[]={C('b'),C('l'),C('a'),C('n'),C('k')};
    auto w=t.lookup_classname(word,word+1);
    assert(t.isctype(C('_'),w) && t.isctype(C('A'),w) && !t.isctype(C('-'),w));
    auto b=t.lookup_classname(blank,blank+5);
    assert(b == std::ctype_base::blank);
    const auto& facet = std::use_facet<std::ctype<C>>(std::locale::classic());
    const C text[] = {C('\n'), C(' '), C('\t'), C('a')};
    std::ctype_base::mask masks[4];
    facet.is(text, text+4, masks);
    assert(!(masks[0] & std::ctype_base::blank) &&
           (masks[1] & std::ctype_base::blank) &&
           (masks[2] & std::ctype_base::blank) &&
           !(masks[3] & std::ctype_base::blank));
    assert(facet.scan_is(std::ctype_base::blank, text, text+4) == text+1);
    assert(facet.scan_not(std::ctype_base::blank, text+1, text+4) == text+3);
    assert(t.isctype(C(' '),b) && t.isctype(C('\t'),b) && !t.isctype(C('\n'),b));
    const C lower[]={C('l'),C('o'),C('w'),C('e'),C('r')};
    const auto folded=t.lookup_classname(lower,lower+5,true);
    assert(t.isctype(C('A'),folded) && t.isctype(C('a'),folded));
    assert(!t.isctype(C('1'),folded));
    assert(!t.isctype(C('A'),0));
    assert(t.value(C('f'),16)==15 && t.value(C('f'),10)==-1 && t.value(C('8'),8)==-1);
    assert(t.translate_nocase(C('A'))==C('a'));
    const C nul[]={C('N'),C('U'),C('L')};
    auto name=t.lookup_collatename(nul,nul+3); assert(name.size()==1 && name[0]==C(0));
}
int main() {
    traits<char>(); traits<wchar_t>();
    std::regex_traits<char> t;
    std::locale custom(std::locale::classic(),new Fold);
    std::locale old=t.imbue(custom); assert(old==std::locale());
    assert(t.translate_nocase('@')=='a' && t.translate('@')=='@' && t.getloc()==custom);
    assert(t.imbue(old)==custom);
    using namespace std::regex_constants;
    std::regex localized;
    localized.imbue(custom);
    localized.assign("\\@[[:DIGIT:]]\\cI",icase);
    assert(std::regex_match("a7\t",localized));
    try { localized.assign("\\c@"); assert(false); }
    catch (const std::regex_error& e) { assert(e.code()==error_escape); }
    std::basic_regex<char,UppercaseTraits> escapes("\\d[\\D]\\s[\\S]\\w[\\W]x",icase);
    assert(std::regex_match("5a !_-X",escapes));
    assert(!std::regex_match("53 !_-X",escapes));
    std::basic_regex<char,CountingTraits> numbers("(x){2}\\1\\x61");
    assert(std::regex_match("xxxa",numbers));
    assert(CountingTraits::decimal==2 && CountingTraits::hex==2);
    numbers.assign("\\(a\\)\\{2\\}\\1",basic);
    assert(std::regex_match("aaa",numbers) && CountingTraits::decimal==4);
    numbers.assign("\\141",awk);
    assert(std::regex_match("a",numbers) && CountingTraits::octal==3);
    syntax_option_type flags=icase|nosubs; flags^=nosubs; assert(flags==icase);
    match_flag_type match=match_not_bol|format_no_copy; match&=~match_not_bol; assert(match==format_no_copy);
    try { throw std::regex_error(error_range); }
    catch(const std::regex_error& e) { assert(e.code()==error_range && std::strlen(e.what())>0); std::regex_error copy=e; assert(copy.code()==e.code()); }
}
