#include <cassert>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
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
        unsigned weights[3][3];
        char names[4];
        unsigned char first_char;
    } data = {};
    __rw::__rw_collate_t header = {};
    header.codeset_off = offsetof(payload, names);
    header.charmap_off = header.codeset_off + 2;
    header.n_char_tab_off = header.w_char_tab_off = offsetof(payload, table);
    header.n_char_off_tab_off = header.w_char_off_tab_off = offsetof(payload, table_offset);
    header.n_char_first_char_off = header.w_char_first_char_off = offsetof(payload, first_char);
    header.weight_tab_off = offsetof(payload, weights);
    header.elm_size = sizeof data.weights[0];
    header.num_elms = 3;
    header.longest_weight = 1;
    header.num_weights = 2;
    data.names[0] = data.names[2] = 'C';
    data.table['a'] = 0;
    data.table['b'] = 1;
    data.table['c'] = 2;
    data.weights[0][1] = data.weights[1][1] = 20;
    data.weights[0][2] = 30;
    data.weights[1][2] = 40;
    data.weights[2][1] = 50;
    data.weights[2][2] = 30;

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

    std::wregex re;
    re.imbue(db);
    re.assign(L"[[=a=]]+");
    assert(std::regex_match(L"aba", re));
    assert(!std::regex_match(L"abc", re));

    traits.imbue(std::locale(classic, new override_collation(path)));
    assert(traits.transform_primary(&a, &a + 1) == "custom");
    assert(unlink(path) == 0);
}
