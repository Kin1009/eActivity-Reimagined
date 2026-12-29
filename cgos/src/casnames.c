/* V210CASUI: the CAS's commands as one item each (math2d.h TOK_CAS), upright like sin(: what a line of maths needs to know of them, so it is
   there without the CAS's own file. What the Catalog has already (solve( ...) keeps the Catalog's item.
   Saved histories and pages hold these numbers: a new name goes at the end, none is ever taken out or moved. */
#include "math2d.h"
#include <string.h>

static char const names[] =
    "cfactor\0" "cpartfrac\0" "together\0" "collect\0" "subst\0" "quo\0" "rem\0" "coeff\0" "degree\0" "numer\0" "denom\0" "propfrac\0" "sqrfree\0" "tlin\0" "tcollect\0"
    "trigcos\0" "trigsin\0" "trigtan\0" "halftan\0" "trig2exp\0" "exp2trig\0" "hyp2exp\0" "lnexpand\0" "powexpand\0" "pow2exp\0" "resultant\0" "discriminant\0"
    "symb2poly\0" "poly2symb\0" "interp\0" "lagrange\0" "hermite\0" "legendre\0" "tchebyshev1\0" "tchebyshev2\0" "cyclotomic\0" "csolve\0" "nsolve\0" "linsolve\0"
    "eliminate\0" "proot\0" "sturmab\0" "sum\0" "product\0" "grad\0" "hessian\0" "divergence\0" "curl\0" "laplacian\0" "curvature\0" "fMin\0" "fMax\0" "Gamma\0"
    "desolve\0" "rsolve\0" "laplace\0" "ilaplace\0" "fseries\0" "fourier\0" "ztrans\0" "invztrans\0" "det\0" "transpose\0" "rref\0" "rank\0" "trace\0" "eigenvalues\0"
    "eigenvectors\0" "diagonalise\0" "jordan\0" "lu\0" "qr\0" "charpoly\0" "ker\0" "image\0" "dot\0" "cross\0" "norm\0" "cholesky\0" "svd\0" "hilbert\0" "vandermonde\0"
    "idn\0" "smod\0" "isprime\0" "ifactor\0" "nextprime\0" "prevprime\0" "ithprime\0" "gcd\0" "lcm\0" "mod\0" "iquo\0" "powmod\0" "invmod\0" "egcd\0" "idivis\0" "euler\0"
    "ichinrem\0" "jacobi_symbol\0" "comb\0" "perm\0" "factorial\0" "bernoulli\0" "dfc\0" "exact\0" "evalf\0" "re\0" "im\0" "conj\0" "arg\0" "evalc\0" "abs\0" "floor\0"
    "ceil\0" "round\0" "sign\0" "max\0" "min\0" "erf\0" "Heaviside\0" "piecewise\0" "mean\0" "median\0" "stddev\0" "variance\0" "sort\0" "makelist\0" "seq\0" "assume\0"
    "Ci\0" "Ei\0" "Si\0" "LambertW\0" "Kronecker\0" "about\0" "acosh\0" "acot\0" "acsc\0" "asec\0" "asinh\0" "atan2\0" "atanh\0" "augment\0" "basis\0" "betad\0"
    "betad_cdf\0" "betad_icdf\0" "binomial_cdf\0" "binomial_icdf\0" "blockmatrix\0" "canonical_form\0" "cauchyd\0" "cauchyd_cdf\0" "cauchyd_icdf\0" "changebase\0"
    "chisquared\0" "chisquared_cdf\0" "chisquared_icdf\0" "coeffs\0" "col\0" "companion\0" "concat\0" "cond\0" "conique\0" "csc\0" "content\0" "convert\0" "correlation\0"
    "count\0" "covariance\0" "czeros\0" "delcols\0" "delrows\0" "diag\0" "dim\0" "divis\0" "divisors\0" "divmod\0" "e2r\0" "egv\0" "egvl\0" "eigenvals\0" "eigenvects\0"
    "equal2diff\0" "erfc\0" "euler_mac_laurin\0" "eval\0" "even\0" "exbisector\0" "exp2pow\0" "expexpand\0" "expln2trig\0" "exponential_regression\0" "exponentiald\0"
    "exponentiald_cdf\0" "exponentiald_icdf\0" "factor_xn\0" "factors\0" "fcoeff\0" "fisherd\0" "fisherd_cdf\0" "fisherd_icdf\0" "float2rational\0" "flatten\0"
    "fourier_an\0" "fourier_bn\0" "fourier_cn\0" "frac\0" "frobenius_norm\0" "froot\0" "function_diff\0" "gammad\0" "gammad_cdf\0" "gammad_icdf\0" "gauss\0" "gbasis\0"
    "genpoly\0" "geometric\0" "geometric_cdf\0" "geometric_icdf\0" "getDenom\0" "getNum\0" "gramschmidt\0" "greduce\0" "hadamard\0" "has\0" "hessenberg\0" "ibasis\0"
    "ibpdv\0" "ibpu\0" "icontent\0" "id\0" "igamma_exp\0" "igcd\0" "iegcd\0" "indets\0" "iquorem\0" "iratrecon\0" "irem\0" "is_cycle\0" "is_permu\0" "is_polynomial\0"
    "kernel\0" "l1norm\0" "l2norm\0" "lcoeff\0" "ldegree\0" "left\0" "length\0" "lgcd\0" "lhs\0" "linear_regression\0" "linfnorm\0" "linspace\0" "list2mat\0" "lll\0"
    "lncollect\0" "logarithmic_regression\0" "lower\0" "lvar\0" "mat2list\0" "matpow\0" "member\0" "mid\0" "mods\0" "mult_c_conjugate\0" "mult_conjugate\0"
    "multinomial\0" "negbinomial\0" "negbinomial_cdf\0" "negbinomial_icdf\0" "nop\0" "nops\0" "normal\0" "normald\0" "normald_cdf\0" "normald_icdf\0" "normalize\0"
    "nprimes\0" "nrows\0" "ncols\0" "odd\0" "order_size\0" "pcar\0" "pcoeff\0" "peval\0" "pmin\0" "poisson\0" "poisson_cdf\0" "poisson_icdf\0" "polar2rectangular\0"
    "polygamma\0" "polynomial_regression\0" "potential\0" "power_regression\0" "powermod\0" "primpart\0" "ptayl\0" "q2a\0" "quorem\0" "r2e\0" "ranm\0" "rat_jordan\0"
    "ratnormal\0" "rectangular2polar\0" "residue\0" "reverse_rsolve\0" "revlist\0" "rhs\0" "roots\0" "row\0" "rotate\0" "rownorm\0" "colnorm\0" "maxnorm\0" "select\0"
    "shift\0" "similarity\0" "sin2costan\0" "sincos\0" "snedecord\0" "snedecord_cdf\0" "snedecord_icdf\0" "split\0" "sq\0" "studentd\0" "studentd_cdf\0" "studentd_icdf\0"
    "sturm\0" "sturmseq\0" "suppress\0" "surd\0" "sylvester\0" "tabvar\0" "tan2sincos\0" "tan2cossin2\0" "tan2sincos2\0" "taylor\0" "tcoeff\0" "tcollectsin\0"
    "total_degree\0" "tran\0" "trigexpand\0" "trigsimplify\0" "trunc\0" "tsimplify\0" "unapply\0" "uniformd\0" "uniformd_cdf\0" "uniformd_icdf\0" "valuation\0"
    "vpotential\0" "weibulld\0" "weibulld_cdf\0" "weibulld_icdf\0" "when\0" "zeros\0" "a2q\0" "acos2asin\0" "acos2atan\0" "asin2acos\0" "asin2atan\0" "atan2acos\0"
    "atan2asin\0" "atrig2ln\0" "cos2sintan\0" "halftan_hyp2exp\0" "rassembler_trigo\0";

/* Letters typed one by one that spell a command, or have begun to (4 of them and more): which ones, a bit each. solve is so drawn as a word
   from there on, not as s, o, l, v and the variable E. t: small letters and digits, n of them */
static bool begins(char const *name, char const *t, int n, int *same)
{
    int i = 0;
    while(i < n && name[i] && name[i] != '(' && (name[i] >= 'A' && name[i] <= 'Z' ? name[i] + 32 : name[i]) == t[i]) i++;
    *same = i;
    return i >= 4 && (i == n || !name[i] || name[i] == '(');
}
uint32_t cas_spelled(char const *t, int n)
{
    static struct { char t[31]; uint32_t bits; } kept[4];     /* (every frame asks about the same few) */
    static uint8_t next;
    if(n < 4 || n > 30) return 0;
    for(int i = 0; i < 4; i++) if(!strncmp(kept[i].t, t, (size_t)n) && !kept[i].t[n]) return kept[i].bits;
    uint32_t bits = 0;
    int same;
    for(int k = 0; k + 4 <= n; k++) {
        if(t[k] >= '0' && t[k] <= '9') continue;
        int most = 0;
        for(char const *p = names; *p; p += strlen(p) + 1) if((*p | 32) == t[k] && begins(p, t + k, n - k, &same) && same > most) most = same;
        for(int c = 0xF100; c < 0xF100 + 482; c++) {
            char const *s = m2_token_text((uint16_t)c);
            if(*s == t[k] && begins(s, t + k, n - k, &same) && same > most) most = same;
        }
        if(most) { bits |= ((1u << most) - 1) << k; k += most - 1; }
    }
    memcpy(kept[next].t, t, (size_t)n);
    kept[next].t[n] = 0;
    kept[next].bits = bits;
    next = (next + 1) & 3;
    return bits;
}
char const *cas_token_name(uint16_t code)
{
    if(code < TOK_CAS) return NULL;
    char const *p = names;
    for(int i = code - TOK_CAS; i && *p; i--) p += strlen(p) + 1;
    return *p ? p : NULL;
}
uint16_t cas_token(char const *t, int n)
{
    int i = 0;
    if(n < 1 || n > 30) return 0;
    for(char const *p = names; *p; p += strlen(p) + 1, i++) if(!strncmp(p, t, (size_t)n) && !p[n]) return (uint16_t)(TOK_CAS + i);
    for(int c = 0xF100; c < 0xF100 + 482; c++) {
        char const *s = m2_token_text((uint16_t)c);
        if(!strncmp(s, t, (size_t)n) && s[n] == '(' && !s[n + 1]) return (uint16_t)c;
    }
    return 0;
}
