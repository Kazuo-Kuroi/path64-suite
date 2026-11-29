#include <cassert>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <list>
#include <locale>
#include <regex>
#include <unistd.h>
#include <loc/_localedef.h>

struct override_collation : std::collate_byname<char> {
    explicit override_collation(const char* name) : std::collate_byname<char>(name) {}

protected:
    std::string do_transform(const char*, const char*) const override { return "custom"; }
};

int main() {
    const std::locale classic = std::locale::classic();
    std::regex_traits<char> traits;
#ifdef __GLIBC__
    traits.imbue(std::locale(classic, new std::collate_byname<char>("C")));
    const char controls[] = {'\1', '\0', '\0'};
    assert(traits.transform_primary(controls, controls + 1) == std::string(1, '\1'));
    assert(traits.transform_primary(controls + 1, controls + 2) == std::string(1, '\0'));
#endif

    // The database gives a and b the same primary weight with different
    // secondary weights. All three characters have distinct full keys.
    struct payload {
        unsigned table_offset;
        unsigned table[256];
        unsigned weights[5][3];
        unsigned element_offsets[2];
        unsigned element_tables[2];
        unsigned char element_first[2];
        unsigned char element_last[2];
        char names[4];
        unsigned char first_char;
    } data = {};
    __rw::__rw_collate_t header = {};
    header.codeset_off = offsetof(payload, names);
    header.charmap_off = header.codeset_off + 2;
    header.n_char_tab_off = header.w_char_tab_off = offsetof(payload, table);
    header.n_char_off_tab_off = header.w_char_off_tab_off = offsetof(payload, table_offset);
    header.n_char_first_char_off = header.w_char_first_char_off = offsetof(payload, first_char);
    header.n_ce_off_tab_off = header.w_ce_off_tab_off = offsetof(payload, element_offsets);
    header.n_ce_tab_off = header.w_ce_tab_off = offsetof(payload, element_tables);
    header.n_ce_first_char_off = header.w_ce_first_char_off = offsetof(payload, element_first);
    header.n_ce_last_char_off = header.w_ce_last_char_off = offsetof(payload, element_last);
    header.weight_tab_off = offsetof(payload, weights);
    header.elm_size = sizeof data.weights[0];
    header.num_elms = 5;
    header.longest_weight = 1;
    header.num_weights = 2;
    header.largest_ce = 2;
    data.names[0] = data.names[2] = 'C';
    data.table['a'] = 0;
    data.table['b'] = 1;
    data.table['c'] = 2;
    data.table['d'] = 4;
    data.weights[0][1] = data.weights[1][1] = 20;
    data.weights[0][2] = 30;
    data.weights[1][2] = 40;
    data.weights[2][1] = 50;
    data.weights[2][2] = 30;
    data.weights[3][1] = 60;
    data.weights[3][2] = 30;
    data.weights[4][1] = 60;
    data.weights[4][2] = 40;
    data.element_offsets[1] = 1;
    data.element_tables[0] = 0x80000001;
    data.element_tables[1] = 3;
    data.element_first[0] = data.element_last[0] = 'c';
    data.element_first[1] = data.element_last[1] = 'h';

    char path[] = "/tmp/path64-primary-collate-XXXXXX";
    int fd = mkstemp(path);
    assert(fd != -1);
    FILE* file = fdopen(fd, "wb");
    assert(file);
    assert(fwrite(&header, sizeof header, 1, file) == 1);
    assert(fwrite(&data, sizeof data, 1, file) == 1);
    assert(fclose(file) == 0);

    __rw::__rw_facet::_C_opts |= __rw::__rw_facet::_C_use_libstd;
    const std::locale db(std::locale(classic, new std::collate_byname<char>(path)),
                         new std::collate_byname<wchar_t>(path));
    traits.imbue(db);
    const char a = 'a', b = 'b', c = 'c';
    assert(traits.transform(&a, &a + 1) == "\x14\x01\x1e\x01");
    assert(traits.transform(&b, &b + 1) == "\x14\x01\x28\x01");
    assert(traits.transform_primary(&a, &a + 1) == std::string(1, char(20)));
    assert(traits.transform_primary(&b, &b + 1) == std::string(1, char(20)));
    assert(traits.transform_primary(&c, &c + 1) == std::string(1, char(50)));
    assert(traits.transform_primary(&a, &a).empty());
    const char element[] = "cha";
    assert(traits.lookup_collatename(element, element + 2) == "ch");
    assert(traits.lookup_collatename(element, element + 3).empty());

    std::regex narrow;
    narrow.imbue(db);
    narrow.assign("[c[.ch.]]h");
    assert(std::regex_match("ch", narrow));
    assert(std::regex_match("chh", narrow));
    narrow.assign("^([c[.ch.]])+z", std::regex::extended | std::regex::icase);
    std::cmatch match;
    assert(std::regex_search("ChcHz!", match, narrow));
    assert(match.length() == 5 && match.length(1) == 2);
    narrow.assign("^[^[.ch.]]");
    assert(std::regex_search("ca", narrow));
    assert(!std::regex_search("ch", narrow));
    narrow.assign("[[=ch=]]");
    assert(std::regex_match("ch", narrow));
    assert(std::regex_match("d", narrow));
    assert(!std::regex_match("c", narrow));
    assert(!std::regex_match("ca", narrow));
    narrow.assign("[[=d=]]", std::regex::icase);
    assert(std::regex_match("Ch", narrow));

    narrow.assign("[c-[.ch.]]", std::regex::collate);
    assert(std::regex_match("c", narrow));
    assert(std::regex_match("ch", narrow));
    assert(!std::regex_match("d", narrow));
    narrow.assign("[c-d]h", std::regex::collate);
    assert(std::regex_match("ch", narrow)); // Backtrack from ch to c.
    assert(std::regex_match("chh", narrow));
    const std::list<char> linked = {'c', 'h', 'h'};
    assert(std::regex_match(linked.begin(), linked.end(), narrow));
    assert(!std::regex_match("cdh", narrow));
    narrow.assign("[[.ch.]-d]");
    assert(std::regex_match("ch", narrow));
    assert(std::regex_match("d", narrow));
    assert(!std::regex_match("c", narrow));
    try {
        narrow.assign("[d-[.ch.]]", std::regex::collate);
        assert(false);
    } catch (const std::regex_error& e) {
        assert(e.code() == std::regex_constants::error_range);
    }

    narrow.assign("^[^[=d=]]");
    assert(!std::regex_search("ch", narrow));
    assert(std::regex_search("ca", narrow));

    std::wregex re;
    re.imbue(db);
    re.assign(L"[[=a=]]+");
    assert(std::regex_match(L"aba", re));
    assert(!std::regex_match(L"abc", re));
    re.assign(L"[[.ch.]]{2}");
    assert(std::regex_match(L"chch", re));
    assert(!std::regex_match(L"chc", re));
    re.assign(L"[[=ch=]]{2}");
    assert(std::regex_match(L"dch", re));
    assert(!std::regex_match(L"chc", re));
    re.assign(L"[[.ch.]-d]", std::regex::extended | std::regex::collate);
    assert(std::regex_match(L"ch", re));
    assert(std::regex_match(L"d", re));
    assert(!std::regex_match(L"c", re));

    traits.imbue(std::locale(classic, new override_collation(path)));
    assert(traits.transform_primary(&a, &a + 1) == "custom");
    assert(unlink(path) == 0);
}
