// UNSUPPORTED: c++98, c++03

static int values[] = {5, 12};

static int function_target(int value) {
    return value + 2;
}

template<class T> struct Engine {
    static constexpr unsigned calls = sizeof(T);
    static constexpr double scale = 1.25;
    static constexpr int stored = -7;
    static constexpr const int* pointer = &values[1];
    static constexpr const int* null_pointer = nullptr;
    static constexpr const char* text = &"abc"[1];
    static constexpr int (*function)(int) = function_target;
    enum { enumerator = 29 };
    static volatile unsigned runtime;
#if defined(__SIZEOF_INT128__)
    static constexpr unsigned __int128 wide =
        (static_cast<unsigned __int128>(1) << 100) + 13;
#endif
};

template<class T> constexpr int Engine<T>::stored;
template<class T> volatile unsigned Engine<T>::runtime = 9;

template<class T> unsigned measure() {
    Engine<T> engine;
    return 3 * engine.calls;
}

static Engine<double> engine;
static unsigned evaluations;

static Engine<double>* select_engine() {
    ++evaluations;
    return &engine;
}

static unsigned conditional(bool take) {
    return take ? select_engine()->calls : 17U;
}

int main() {
    if (measure<double>() != 3 * sizeof(double) ||
        engine.scale != Engine<double>::scale || engine.scale != 1.25)
        return 1;
    if (conditional(false) != 17 || evaluations != 0)
        return 2;
    if (conditional(true) != sizeof(double) || evaluations != 1)
        return 3;
    const int* address = &select_engine()->stored;
    if (address != &Engine<double>::stored || *address != -7 || evaluations != 2)
        return 4;
    select_engine()->runtime = 11;
    if (engine.runtime != 11 || evaluations != 3)
        return 5;
#if defined(__SIZEOF_INT128__)
    unsigned __int128 wide = select_engine()->wide;
    if ((wide >> 100) != 1 || static_cast<unsigned>(wide) != 13 || evaluations != 4)
        return 6;
#endif
    const unsigned before_pointer = evaluations;
    if (engine.pointer != &values[1] || *select_engine()->pointer != 12 ||
        evaluations != before_pointer + 1 || engine.null_pointer != nullptr ||
        engine.text[0] != 'b' || engine.function(3) != 5)
        return 7;
    if (select_engine()->enumerator != 29 || evaluations != before_pointer + 2)
        return 8;
}
