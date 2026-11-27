#include <cassert>
#include <locale>
#include <regex>
#include <string>

// Order the letters as c, b, a so that the range [c-a] requires collation.
template<class CharT>
struct reverse_letters : std::collate<CharT> {
    typedef std::basic_string<CharT> string_type;

protected:
    string_type do_transform(const CharT* first, const CharT* last) const override {
        string_type key(first, last);
        for (CharT& c : key)
            if (c >= CharT('a') && c <= CharT('c'))
                c = CharT('c' - (c - CharT('a')));
        return key;
    }
};

struct alternate_traits : std::regex_traits<char> {
    char translate(char c) const { return c == '@' ? 'a' : c; }

    template<class Iterator>
    std::string transform_primary(Iterator first, Iterator last) const {
        if (first != last && *first == '!') return {};
        if (first != last && (*first == '@' || *first == 'A')) return "a";
        return std::regex_traits<char>::transform_primary(first, last);
    }
};

int main() {
    using namespace std::regex_constants;

    std::regex range;
    range.imbue(std::locale(std::locale::classic(), new reverse_letters<char>));
    range.assign("[c-a]+", collate);
    assert(std::regex_match("cab", range));
    assert(!std::regex_match("cad", range));
    range.assign("[^C-A]", collate | icase | extended);
    assert(!std::regex_match("b", range));
    assert(std::regex_match("d", range));
    range.assign("[[.c.]-[.a.]]", collate);
    assert(std::regex_match("b", range));
    try {
        range.assign("[a-c]", collate);
        assert(false);
    } catch (const std::regex_error& e) {
        assert(e.code() == error_range);
    }
    assert(std::regex_match("b", range));
    assert(std::regex_match("b", std::regex("[a-c]", collate)));
    assert(std::regex_match("b", std::regex("[a-c]")));

    std::wregex wide;
    wide.imbue(std::locale(std::locale::classic(), new reverse_letters<wchar_t>));
    wide.assign(L"[c-a]", collate | basic);
    assert(std::regex_match(L"b", wide));
    assert(!std::regex_match(L"d", wide));
    wide.assign(L"[[=space=]]", basic);
    assert(std::regex_match(L" ", wide));

    typedef std::basic_regex<char, alternate_traits> custom_regex;
    assert(std::regex_match("@aa", custom_regex("([a])a\\1", collate)));
    assert(!std::regex_match("@", custom_regex("a", collate | icase)));
    assert(std::regex_match("@Aax", custom_regex("[[=a=]]+x", extended)));
    assert(!std::regex_match("b", custom_regex("[[=a=]]")));
    assert(std::regex_match("b", custom_regex("[^[:digit:][=a=]]")));
    assert(!std::regex_match("@", custom_regex("[^[:digit:][=a=]]")));
    assert(std::regex_match(" ", std::regex("[[=space=]]", basic)));
    assert(!std::regex_match("m", std::regex("[[=M=]]")));
    assert(std::regex_match("m", std::regex("[[=M=]]", icase)));
    try {
        custom_regex invalid("[[=!=]]");
        assert(false);
    } catch (const std::regex_error& e) {
        assert(e.code() == error_collate);
    }
    try {
        std::regex invalid("[[=a=]-c]");
        assert(false);
    } catch (const std::regex_error& e) {
        assert(e.code() == error_range);
    }
}
