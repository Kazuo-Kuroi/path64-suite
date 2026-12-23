#!/bin/sh
# Links and runs small programs with each linker the driver can select.
#
#   check-linkers.sh <directory of pathcc and pathCC> <linker>...
#
# x86-64 Linux with glibc only. Prints one line per case and exits with a
# failure status if any case fails.

bin=$1
shift
[ -x "$bin/pathcc" ] || { echo "usage: $0 <bin directory> <linker>..." >&2; exit 2; }
dir=$(mktemp -d) || exit 2
trap 'rm -rf "$dir"' EXIT
cd "$dir" || exit 2
failed=0

cat > hello.c <<'EOF'
#include <stdio.h>
int main(void) { puts("hello"); return 0; }
EOF
cat > math.c <<'EOF'
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(int argc, char **argv)
{
    int (*volatile compare)(const char *, const char *) = strcmp;
    printf("%d %.3f %d\n", (int) strlen("four"), cbrt(argc * 27.0),
           compare("a", "a"));
    return 0;
}
EOF
cat > lib.cc <<'EOF'
#include <stdexcept>
int counter = 40;
__thread int per_thread = 1;
void fail(const char *why) { ++counter; throw std::runtime_error(why); }
EOF
cat > main.cc <<'EOF'
#include <iostream>
#include <string>
#include <stdexcept>
extern int counter;
extern __thread int per_thread;
void fail(const char *why);
struct Global {
    std::string name;
    Global() : name("global") { ++counter; }
    ~Global() { std::cout << "end" << std::endl; }
} global;
int main()
{
    try {
        fail("oops");
    } catch (const std::exception &e) {
        std::cout << global.name << ' ' << e.what() << ' '
                  << counter + per_thread << ' ';
    }
    return 0;
}
EOF
cat > start.c <<'EOF'
int value = 7;
void _start(void)
{
    __asm__ volatile("syscall" : : "a"(60L), "D"((long) value * 6));
}
EOF
cat > versioned.c <<'EOF'
int hidden_one(void) { return 1; }
int shown(void) { return hidden_one() + 1; }
EOF
echo '{ global: shown; local: *; };' > versioned.map

"$bin/pathcc" -O2 -c hello.c math.c start.c 2>/dev/null
"$bin/pathcc" -O2 -fPIC -c versioned.c 2>/dev/null
"$bin/pathCC" -O2 -fPIC -c lib.cc 2>/dev/null
"$bin/pathCC" -O2 -c main.cc 2>/dev/null
# With -ipa the objects hold the compiler's intermediate form.
"$bin/pathcc" -O2 -ipa -c math.c -o math-ipa.o 2>/dev/null
"$bin/pathCC" -O2 -ipa -c lib.cc -o lib-ipa.o 2>/dev/null
"$bin/pathCC" -O2 -ipa -fPIC -c lib.cc -o libpic-ipa.o 2>/dev/null
"$bin/pathCC" -O2 -ipa -c main.cc -o main-ipa.o 2>/dev/null
for object in hello math start versioned lib main \
              math-ipa lib-ipa libpic-ipa main-ipa; do
    [ -f $object.o ] || { echo "FAIL compiling $object" >&2; exit 1; }
done

# glibc's static printf and strtold need long double helpers that compiler-rt
# lacks. ld.bfd takes them from the host's libgcc only if that follows libc.a.
static_libc="-Wl,-u,printf,-u,strtold,-u,strtof128_l $(gcc -print-file-name=libc.a)
             $(gcc -print-libgcc-file-name)"

# check <name> <expected output> <expected status> -- <command>...
# Runs the command (a link), then ./out.
check() {
    name=$1 want=$2 want_status=$3
    shift 4
    case "$linker, $name" in
    illumos,*", static")
        # It has no __init_array_start and friends and no IRELATIVE relocations.
        echo "skip $linker: $name (glibc's libc.a is not supported)"
        return ;;
    esac
    rm -f out
    if ! "$@" > log 2>&1 || [ ! -f out ]; then
        echo "FAIL $linker: $name (link)"
        sed -n '1,8s/^/    /p' log
        failed=1
        return
    fi
    got=$(./out 2>run.log)
    status=$?
    if [ "$got" = "$want" ] && [ $status -eq "$want_status" ]; then
        echo "ok   $linker: $name"
    else
        echo "FAIL $linker: $name (run: status $status, output '$got')"
        sed -n '1,4s/^/    /p' run.log
        failed=1
    fi
}

shared_library() {
    "$bin/pathCC" "$fuse" -shared -Wl,-soname,liblib.so lib.o -o liblib.so &&
    "$bin/pathCC" "$fuse" main.o -L. -llib -Wl,-rpath,. -o out
}

ipa_archive() {
    rm -f libipa.a
    ar cr libipa.a lib-ipa.o &&
    "$bin/pathCC" "$fuse" -O2 -ipa main-ipa.o -L. -lipa -o out
}

ipa_shared_library() {
    "$bin/pathCC" "$fuse" -O2 -ipa -fPIC -shared -Wl,-soname,libpic.so \
        libpic-ipa.o -o libpic.so &&
    "$bin/pathCC" "$fuse" -O2 -ipa main-ipa.o -L. -lpic -Wl,-rpath,. -o out
}

version_script() {
    "$bin/pathcc" "$fuse" -shared -Wl,--version-script=versioned.map \
        versioned.o -o libversioned.so || return 1
    nm -D libversioned.so | grep ' shown' &&
    ! nm -D libversioned.so | grep hidden_one || return 1
    printf '#!/bin/sh\necho versioned\n' > out
    chmod +x out
}

cxx_output='global oops 43 end'
for linker; do
    fuse=-fuse-ld=$linker
    check "C" hello 0 -- "$bin/pathcc" "$fuse" hello.o -o out
    check "C, libm" "4 3.000 0" 0 -- "$bin/pathcc" "$fuse" math.o -lm -o out
    check "C, static" "4 3.000 0" 0 -- "$bin/pathcc" "$fuse" -static math.o -lm $static_libc -o out
    check "freestanding" "" 42 -- "$bin/pathcc" "$fuse" -static -nostdlib start.o -o out
    check "C++" "$cxx_output" 0 -- "$bin/pathCC" "$fuse" main.o lib.o -o out
    check "C++, static" "$cxx_output" 0 -- \
        "$bin/pathCC" "$fuse" -static main.o lib.o $static_libc -o out
    check "C++, shared library" "$cxx_output" 0 -- shared_library
    check "version script" versioned 0 -- version_script
    check "C, -ipa" "4 3.000 0" 0 -- \
        "$bin/pathcc" "$fuse" -O2 -ipa math-ipa.o -lm -o out
    check "C++, -ipa" "$cxx_output" 0 -- \
        "$bin/pathCC" "$fuse" -O2 -ipa main-ipa.o lib-ipa.o -o out
    check "C++, -ipa with ordinary objects" "$cxx_output" 0 -- \
        "$bin/pathCC" "$fuse" -O2 -ipa main-ipa.o lib.o -o out
    check "C++, -ipa archive" "$cxx_output" 0 -- ipa_archive
    check "C++, -ipa shared library" "$cxx_output" 0 -- ipa_shared_library
done
exit $failed
