// The legacy compiler resource header can hide C99 macros in strict C++ mode.
#if defined (_RWSTD_CXX11) && !defined (DECIMAL_DIG) && defined (__DECIMAL_DIG__)
#  define DECIMAL_DIG __DECIMAL_DIG__
#endif
