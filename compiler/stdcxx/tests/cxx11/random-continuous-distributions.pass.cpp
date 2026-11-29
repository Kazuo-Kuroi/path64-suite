// Original continuous-distribution CDF, moments, type and stream regressions.
// UNSUPPORTED: c++98, c++03
#include <random>
#include <sstream>
#include <cmath>
#include <cassert>
#include <stdint.h>

template<class D,class CDF> void cdf_bins(D d,CDF cdf) {
    const unsigned seeds[]={37,401,2029};
    const int n=30000; unsigned bins[10]={};
    for(unsigned seed:seeds) {
        std::mt19937 engine(seed);
        for(int i=0;i<n;++i) {
            auto x=d(engine); assert(x>=d.min() && x<=d.max());
            double p=cdf(double(x)); assert(p>=0 && p<=1);
            ++bins[p==1?9:int(p*10)];
        }
    }
    double chi=0;
    for(unsigned count:bins) { double diff=double(count)-3*n/10; chi+=diff*diff/(3*n/10); }
    assert(chi<75);
}
template<class D> void moments(D d,double mean,double variance,double fourth) {
    std::mt19937 engine(715); const int n=120000; double sum=0,second=0;
    for(int i=0;i<n;++i) { double x=double(d(engine))-mean; sum+=x; second+=x*x; }
    assert(std::abs(sum/n)<6*std::sqrt(variance/n));
    assert(std::abs(second/n-variance)<6*std::sqrt((fourth-variance*variance)/n));
}
template<class D> void state(D d,typename D::param_type alternate) {
    auto saved=d; std::mt19937 a(17),b(17); D other(alternate);
    for(int i=0;i<20;++i) assert(d(a,alternate)==other(b));
    assert(d==saved); d.reset(); assert(d==saved);
    std::stringstream stream; stream.setf(std::ios::hex,std::ios::basefield); stream.precision(2); stream.fill('*');
    auto flags=stream.flags(); stream<<d;
    assert(stream.flags()==flags && stream.precision()==2 && stream.fill()=='*');
    D copy; stream>>copy; assert(copy==d && stream.flags()==flags);
    std::mt19937 c(41),e(41); for(int i=0;i<20;++i) assert(copy(c)==d(e));
    std::istringstream bad("bad"); bad>>d; assert(bad.fail() && d==saved);
    std::istringstream throwing("bad"); throwing.exceptions(std::ios::failbit);
    try { throwing>>d; assert(false); } catch(const std::ios_base::failure&) {} assert(d==saved);
}
template<class R> void types() {
    state(std::weibull_distribution<R>(R(.5),R(1.234567890123456789L)),typename std::weibull_distribution<R>::param_type(2,3));
    state(std::extreme_value_distribution<R>(R(-2.123456789012345678L),R(.5)),typename std::extreme_value_distribution<R>::param_type(1,3));
    state(std::chi_squared_distribution<R>(R(.123456789012345678L)),typename std::chi_squared_distribution<R>::param_type(5));
    state(std::cauchy_distribution<R>(R(-1.234567890123456789L),R(2.5)),typename std::cauchy_distribution<R>::param_type(3,1));
    state(std::fisher_f_distribution<R>(R(.5),R(2.123456789012345678L)),typename std::fisher_f_distribution<R>::param_type(4,6));
    state(std::student_t_distribution<R>(R(2.123456789012345678L)),typename std::student_t_distribution<R>::param_type(5));
}
struct ZeroThenMidpoint {
    typedef unsigned result_type;
    unsigned calls;
    ZeroThenMidpoint() : calls(0) {}
    static constexpr unsigned min() { return 0; }
    static constexpr unsigned max() { return 0xffffffffU; }
    unsigned operator()() { return calls++?0x80000000U:0; }
};

template<class R> struct FixedDraws {
    typedef uint64_t result_type;
    const result_type* values;
    std::size_t count, consumed;
    template<std::size_t N> explicit FixedDraws(const result_type (&draws)[N])
        : values(draws), count(N), consumed(0) {}
    static constexpr result_type min() { return 0; }
    static constexpr result_type max() { return UINT64_MAX; }
    static constexpr std::size_t width() {
        return (std::numeric_limits<R>::digits+63)/64;
    }
    result_type operator()() {
        const std::size_t index=consumed++;
        assert(index/width()<count);
        return index%width()+1==width() ? values[index/width()] : 0;
    }
};

template<class R> void weibull_scaling() {
    const R maximum=(std::numeric_limits<R>::max)();
    const long double limit=std::log(static_cast<long double>(maximum));
    const R scales[]={maximum,(std::numeric_limits<R>::min)()};
    const R uniforms[]={R(0.5),R(0.875)};
    const uint64_t draws[]={UINT64_C(1)<<63,UINT64_C(7)<<61};
    for (unsigned i=0;i<2;++i) {
        const R exponential=-std::log1p(-uniforms[i]);
        const long double log_base=std::log(static_cast<long double>(exponential));
        const R shape=static_cast<R>(std::abs(log_base)/(1.5L*limit));
        const long double log_expected=std::log(static_cast<long double>(scales[i]))+
                                       log_base/shape;
        const uint64_t sequence[]={draws[i]};
        FixedDraws<R> engine(sequence);
        const R result=std::weibull_distribution<R>(shape,scales[i])(engine);
        assert(result>0 && std::isfinite(result) && engine.consumed==engine.width());
        assert(std::abs(std::log(static_cast<long double>(result))-log_expected)<
               32*std::numeric_limits<R>::epsilon()*limit);
    }
}

template<class R> void location_scale_tails() {
    const uint64_t half=UINT64_C(1)<<63;
    const uint64_t tail[]={4}, right_tail[]={UINT64_MAX-3}, endpoint[]={0,half};
    const R tolerance=16*std::numeric_limits<R>::epsilon();
    const long double pi=std::acos(-1.0L);
    FixedDraws<R> left(tail), right(right_tail), right_control(right_tail);
    const R left_value=std::cauchy_distribution<R>()(left);
    const R right_u=std::generate_canonical<R,std::numeric_limits<R>::digits>(right_control);
    const R right_value=std::cauchy_distribution<R>()(right);
    assert(std::abs(left_value/(-1/std::tan(std::ldexp(pi,-62)))-1)<tolerance);
    assert(std::abs(right_value*std::tan(pi*(1-static_cast<long double>(right_u)))-1)<
           tolerance);
    assert(left.consumed==left.width() && right.consumed==right.width());

    FixedDraws<R> midpoint(endpoint);
    assert(std::cauchy_distribution<R>(3,2)(midpoint)==3);
    assert(midpoint.consumed==2*midpoint.width());

    const R maximum=(std::numeric_limits<R>::max)();
    const uint64_t draws[]={3*(half/2),half/32};
    const R uniforms[]={R(0.75),R(1)/64};
    const R locations[]={-maximum,maximum};
    for (unsigned i=0;i<2;++i) {
        const R quantile=std::log(-std::log(uniforms[i]));
        const R expected=maximum*(locations[i]/maximum-quantile);
        const uint64_t sequence[]={draws[i]};
        FixedDraws<R> engine(sequence);
        const R value=std::extreme_value_distribution<R>(locations[i],maximum)(engine);
        assert(std::isfinite(value) && std::abs(value/expected-1)<tolerance);
        assert(engine.consumed==engine.width());
    }
}

template<class R> void small_degrees() {
    const uint64_t quarter=UINT64_C(1)<<62;
    const uint64_t half=2*quarter, three_quarters=3*quarter;
    const uint64_t first[]={three_quarters,half,quarter};
    const uint64_t second[]={quarter,half,quarter};
    const uint64_t fisher_draws[]={three_quarters,half,quarter,half,
                                   quarter,half,quarter,half};
    const uint64_t zero_draws[]={three_quarters,half,quarter,0,quarter,half,quarter,0};
    const R tiny=(std::numeric_limits<R>::denorm_min)();
    const R parameters[]={R(1)/(4*std::numeric_limits<R>::max_exponent),tiny};
    for (R n:parameters) {
        if (n==0) continue;
        FixedDraws<R> first_control(first), second_control(second);
        const R expected=std::gamma_distribution<R>(1+n/2)(first_control)/
                         std::gamma_distribution<R>(1+n/2)(second_control);
        FixedDraws<R> samples(fisher_draws);
        const R value=std::fisher_f_distribution<R>(n,n)(samples);
        assert(std::isfinite(value) && samples.consumed==8*samples.width());
        assert(std::abs(value/expected-1)<64*std::numeric_limits<R>::epsilon());
        FixedDraws<R> zeros(zero_draws);
        assert(std::abs(std::fisher_f_distribution<R>(n,n)(zeros)/expected-1)<
               64*std::numeric_limits<R>::epsilon());
        FixedDraws<R> left(fisher_draws), right(fisher_draws);
        assert(std::fisher_f_distribution<R>(n,2*n)(left)==0);
        assert(std::isinf(std::fisher_f_distribution<R>(2*n,n)(right)));
    }

    const long double limit=std::log(static_cast<long double>((std::numeric_limits<R>::max)()));
    const R n=static_cast<R>(std::log(2.0L)/(0.75L*limit));
    const uint64_t student_draws[]={three_quarters,half,quarter,half,quarter,half};
    FixedDraws<R> normal_draws(first), gamma_draws(second), samples(student_draws);
    const R normal=std::normal_distribution<R>()(normal_draws);
    const R gamma=std::gamma_distribution<R>(1+n/2)(gamma_draws);
    const long double log_expected=std::log(static_cast<long double>(normal))-
        (std::log(static_cast<long double>(gamma))+std::log(2.0L/n))/2+
        std::log(2.0L)/n;
    const R value=std::student_t_distribution<R>(n)(samples);
    assert(std::isfinite(value) && value>0 && samples.consumed==6*samples.width());
    assert(std::abs(std::log(static_cast<long double>(value))-log_expected)<
           32*std::numeric_limits<R>::epsilon()*limit);
    const uint64_t zero_normal[]={half,three_quarters,quarter,half,quarter,half};
    FixedDraws<R> zero_sample(zero_normal);
    assert(std::student_t_distribution<R>(n)(zero_sample)==0);
    assert(zero_sample.consumed==6*zero_sample.width());
}

int main() {
    weibull_scaling<float>();
    weibull_scaling<double>();
    weibull_scaling<long double>();
    location_scale_tails<float>();
    location_scale_tails<double>();
    location_scale_tails<long double>();
    small_degrees<float>();
    small_degrees<double>();
    small_degrees<long double>();
    ZeroThenMidpoint endpoint;
    float value=std::extreme_value_distribution<float>()(endpoint);
    assert(std::isfinite(value) && endpoint.calls==2);
    ZeroThenMidpoint zero;
    assert(std::weibull_distribution<float>()(zero)==0 && zero.calls==1);
    const double pi=std::acos(-1.);
    cdf_bins(std::weibull_distribution<>(2,3),[](double x){return -std::expm1(-(x/3)*(x/3));});
    cdf_bins(std::extreme_value_distribution<>(2,3),[](double x){return std::exp(-std::exp(-(x-2)/3));});
    cdf_bins(std::chi_squared_distribution<>(2),[](double x){return -std::expm1(-x/2);});
    cdf_bins(std::chi_squared_distribution<>(1),[](double x){return std::erf(std::sqrt(x/2));});
    cdf_bins(std::cauchy_distribution<>(2,3),[pi](double x){return .5+std::atan((x-2)/3)/pi;});
    cdf_bins(std::fisher_f_distribution<>(2,2),[](double x){return x/(1+x);});
    cdf_bins(std::fisher_f_distribution<>(4,4),[](double x){double z=x/(1+x);return z*z*(3-2*z);});
    cdf_bins(std::student_t_distribution<>(1),[pi](double x){return .5+std::atan(x)/pi;});
    cdf_bins(std::student_t_distribution<>(2),[](double x){return .5+x/(2*std::sqrt(2+x*x));});
    // Float and long-double samplers must preserve the same parameterized law.
    cdf_bins(std::weibull_distribution<float>(2,3),[](double x){return -std::expm1(-(x/3)*(x/3));});
    cdf_bins(std::student_t_distribution<long double>(2),[](double x){return .5+x/(2*std::sqrt(2+x*x));});
    double wmean=3*std::tgamma(1.5),wv=9-wmean*wmean;
    double wfourth=81*std::tgamma(3.)-4*wmean*27*std::tgamma(2.5)+6*wmean*wmean*9-3*std::pow(wmean,4);
    moments(std::weibull_distribution<>(2,3),wmean,wv,wfourth);
    double ev=9*pi*pi/6;
    moments(std::extreme_value_distribution<>(2,3),2+3*.5772156649015328606,ev,5.4*ev*ev);
    moments(std::chi_squared_distribution<>(5),5,10,5.4*100);
    moments(std::student_t_distribution<>(8),0,8./6,4.5*(8./6)*(8./6));
    double raw[5]={1};
    for(int r=1;r<=4;++r) raw[r]=raw[r-1]*2*(10+2*(r-1))/(20-2*r);
    double mean=raw[1],variance=raw[2]-mean*mean;
    moments(std::fisher_f_distribution<>(10,20),mean,variance,raw[4]-4*mean*raw[3]+6*mean*mean*raw[2]-3*std::pow(mean,4));
    types<float>(); types<double>(); types<long double>();
    std::weibull_distribution<> w(2,3),saved=w; std::istringstream truncated("7"); truncated>>w; assert(truncated.fail() && w==saved);
    std::wstringstream wide; std::chi_squared_distribution<long double> chi(.123456789012345678L),copy;
    wide<<chi; wide>>copy; assert(copy==chi);
}
