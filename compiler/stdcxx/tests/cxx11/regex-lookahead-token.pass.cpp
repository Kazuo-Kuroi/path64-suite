// Original regression for lookahead scope and token iterator ownership.
// UNSUPPORTED: c++98, c++03
#include <regex>
#include <cassert>

int main() {
    using namespace std;
    cmatch m;
    const regex atomic("(?=(a+))a*b\\1");
    assert(!regex_match("aaba", m, atomic)); // Lookahead cannot backtrack.
    assert(regex_search("aaba", m, atomic) && m.position() == 1 && m[1] == "a");
    const regex outer("(a)(?=\\1)a");
    assert(regex_match("aa", m, outer) && m[1] == "a");
    const regex zero("(?=a)");
    assert(regex_search("a", m, zero) && m.length() == 0);
    assert(!regex_search("a", m, zero, regex_constants::match_not_null));
    const regex branch("(?!(a))b|(a)");
    assert(regex_match("a", m, branch) && !m[1].matched && m[2] == "a");

    const string input = ",a,,b,";
    const regex comma("(,)");
    sregex_token_iterator it(input.begin(), input.end(), comma, {-1, 1}), end;
    const char* expected[] = {"", ",", "a", ",", "", ",", "b", ","};
    for (auto token : expected) {
        assert(it != end && it->str() == token);
        auto copy = it++;
        assert(copy->str() == token);
    }
    assert(it == end);

    const string trailing = "a,tail";
    sregex_token_iterator tail(trailing.begin(), trailing.end(), comma, -1);
    ++tail;
    assert(tail->str() == "tail" && tail->matched);
    it = tail++;
    assert(tail == end && it->str() == "tail");
    sregex_token_iterator no_match(trailing.begin(), trailing.end(), zero, -1,
                                   regex_constants::match_not_null);
    assert(no_match->str() == trailing && no_match->matched);
    assert(++no_match == end);
    const string empty;
    sregex_token_iterator empty_input(empty.begin(), empty.end(), comma, -1);
    assert(empty_input != end && empty_input->matched && empty_input->length() == 0);
    assert(++empty_input == end);
    assert(sregex_token_iterator(input.begin(), input.end(), comma, vector<int>()) == end);
}
