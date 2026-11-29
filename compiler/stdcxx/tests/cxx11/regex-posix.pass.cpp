// Original checks for POSIX grammar dispatch and match selection.
// UNSUPPORTED: c++98, c++03
#include <regex>
#include <cassert>

int main() {
    using namespace std;
    using namespace std::regex_constants;
    cmatch match;
    const char input[] = "zaa";
    assert(regex_search(input,match,regex("a|aa",extended)));
    assert(match.position()==1 && match.str()=="aa");
    assert(regex_search(input,match,regex("a|aa")));
    assert(match.position()==1 && match.str()=="a");
    assert(regex_search("aaab",match,regex("(a|aa)(a|ab|b)",extended)));
    assert(match.str()=="aaab" && match.str(1)=="aa" && match.str(2)=="ab");
    assert(regex_match("aaa",match,regex("(a|aa)(a|aa)",extended)));
    assert(match.str(1)=="aa" && match.str(2)=="a");
    assert(regex_search("axxxxx",match,regex("a|x+",extended)) && match.str()=="a");
    assert(regex_match("(a)+?|",regex("(a)+?|",basic)));
    assert(regex_match("abab",regex("^\\(ab\\)\\1$",basic)));
    assert(regex_match("aba",regex("\\(\\(a\\)\\{0,1\\}b\\)\\2",basic)));
    assert(!regex_match("b",regex("\\(\\(a\\)\\{0,1\\}b\\)\\2",basic)));
    assert(!regex_match(L"b",wregex(L"\\(\\(a\\)\\{0,1\\}b\\)\\2",grep)));
    assert(regex_match("b",regex("\\(\\(a*\\)b\\)\\2",basic)));
    assert(regex_match("b",regex("((a)?b)\\2")));
    assert(regex_match("abab",regex("\\(ab\\)\\{2\\}",basic)));
    assert(regex_match("*",regex("^*$",basic)));
    assert(regex_match("a^b",regex("a^b",basic)));
    assert(regex_match("]",regex("[]a]",extended)));
    assert(regex_match(" ",regex("[[.space.]]",extended)));
    assert(regex_match("A7\t",regex("[[:alpha:]][[:digit:]][[:blank:]]",extended)));
    assert(regex_match("\\",regex("[\\]",extended)));
    const char line_break[] = {'a','\n','b'};
    assert(regex_match(line_break,line_break+3,regex("a.b",extended)));
    assert(!regex_match(line_break,line_break+3,regex("a.b")));
    assert(regex_match("!",regex("[\\41]",awk)));
    assert(regex_match("a1",regex("\\1411",awk)));
    assert(regex_search("xx",match,regex("never\n\nabsent",grep)));
    assert(match.length()==0);
    assert(regex_search("aaa",match,regex("a\naa",egrep)) && match.str()=="aa");
    assert(regex_match(L"bbbb",wregex(L"b{2,4}",extended)));
    try { regex bad("\\(\\1\\)",basic); assert(false); }
    catch (const regex_error& e) { assert(e.code()==error_backref); }
    try { regex bad("[[.unrecognized.]]",extended); assert(false); }
    catch (const regex_error& e) { assert(e.code()==error_collate); }
    try { regex bad("a+?",extended); assert(false); }
    catch (const regex_error& e) { assert(e.code()==error_badrepeat); }
}
