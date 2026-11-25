// Original sample-size-aware moment checks for the eight reference cases.
// UNSUPPORTED: c++98, c++03
#include <cassert>
#include <cmath>
#include <cstdio>
#include <random>

struct Moments {
    double mean;
    double variance;
    double standardized[9];
};

// Recover central moments from cumulants with the first cumulant set to zero.
static Moments from_cumulants(double mean, const double (&cumulant)[9]) {
    Moments result = {mean, cumulant[2], {1}};
    double central[9] = {1};
    double scale = 1;
    for (int order = 1; order <= 8; ++order) {
        double choose = 1;
        for (int k = 1; k <= order; ++k) {
            if (k >= 2)
                central[order] += choose * cumulant[k] * central[order-k];
            choose *= double(order-k)/k;
        }
        scale *= std::sqrt(result.variance);
        result.standardized[order] = central[order]/scale;
    }
    return result;
}

template<class Ratio>
static Moments discrete(double mean, double variance, double mass,
                        int last, Ratio ratio) {
    Moments result = {mean, variance, {}};
    for (int x = 0; x <= last; ++x) {
        double z = (x-mean)/std::sqrt(variance);
        double term = mass;
        for (double& moment : result.standardized) {
            moment += term;
            term *= z;
        }
        mass *= ratio(x);
    }
    assert(std::abs(result.standardized[0]-1) < 1e-12);
    assert(std::abs(result.standardized[2]-1) < 1e-12);
    return result;
}

static Moments gamma(double shape, double scale) {
    double cumulant[9] = {};
    cumulant[1] = shape*scale;
    for (int k = 2; k <= 8; ++k)
        cumulant[k] = (k-1)*scale*cumulant[k-1];
    return from_cumulants(cumulant[1], cumulant);
}

static Moments gumbel(double location, double scale) {
    // For order k >= 2, the Gumbel cumulant is (k-1)! zeta(k) scale^k.
    const double zeta[] = {0, 0, 1.6449340668482264, 1.2020569031595943,
        1.0823232337111382, 1.0369277551433699, 1.0173430619844491,
        1.0083492773819228, 1.0040773561979443};
    double cumulant[9] = {};
    double factor = scale;
    for (int k = 2; k <= 8; ++k) {
        factor *= (k-1)*scale;
        cumulant[k] = factor*zeta[k];
    }
    return from_cumulants(location+scale*0.5772156649015329, cumulant);
}

static Moments student(double degrees) {
    Moments result = {0, degrees/(degrees-2), {1}};
    for (int k = 2; k <= 8; k += 2)
        result.standardized[k] = result.standardized[k-2]*(k-1) *
            (degrees-2)/(degrees-k);
    return result;
}

template<class Distribution>
static void check(const char* name, Distribution d, const Moments& law) {
    const unsigned seeds[] = {43, 691, 3917};
    const int draws = 100000;
    const int samples = 3*draws;
    double sums[4] = {};
    const double sigma = std::sqrt(law.variance);
    for (unsigned seed : seeds) {
        std::mt19937 engine(seed);
        for (int i = 0; i < draws; ++i) {
            // Exercise the parameter overload as well as the stored state.
            const double x = seed == seeds[1] ? d(engine, d.param()) : d(engine);
            assert(std::isfinite(x) && x >= d.min() && x <= d.max());
            const double z = (x-law.mean)/sigma;
            double term = z;
            for (double& sum : sums) {
                sum += term;
                term *= z;
            }
        }
    }
    // Center on the theoretical mean and variance. For Z^k the variance
    // is E[Z^(2k)] - E[Z^k]^2, so each check uses its own standard error.
    for (int k = 1; k <= 4; ++k) {
        const double expected = law.standardized[k];
        const double se = std::sqrt(
            (law.standardized[2*k]-expected*expected)/samples);
        const double error = std::abs(sums[k-1]/samples-expected);
        if (!(error < 6*se))
            std::fprintf(stderr, "%s moment %d: error %g exceeds %g\n",
                         name, k, error, 6*se);
        assert(error < 6*se);
    }
}

int main() {
    const double p = 1./32, q = 1-p;
    check("binomial", std::binomial_distribution<>(30,p),
          discrete(30*p, 30*p*q, std::pow(q,30), 30,
                   [=](int x) { return (30-x)*p/((x+1)*q); }));
    check("geometric", std::geometric_distribution<>(.25),
          discrete(3, 12, .25, 300, [](int) { return .75; }));
    check("negative binomial", std::negative_binomial_distribution<>(30,p),
          discrete(30*q/p, 30*q/(p*p), std::pow(p,30), 4000,
                   [=](int x) { return (30+x)*q/(x+1); }));
    check("Poisson", std::poisson_distribution<>(20),
          discrete(20, 20, std::exp(-20.), 100,
                   [](int x) { return 20./(x+1); }));
    check("gamma", std::gamma_distribution<>(.5,2), gamma(.5,2));
    check("chi squared", std::chi_squared_distribution<>(.5), gamma(.25,2));
    check("extreme value", std::extreme_value_distribution<>(.5,2),
          gumbel(.5,2));
    check("Student t", std::student_t_distribution<>(100), student(100));
}
