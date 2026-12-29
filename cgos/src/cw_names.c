/* V210CAS: the CAS app's words (cw.h): what can be typed by name, with an example each, and the menus by task.
   Names Calculate knows too (compsq, together, polydiv, logcombine) mean the same here. */
#include "cw.h"
#include <string.h>

cw_cmd_t const cw_cmds[] = {
    { "simplify", "(sum)", "simplify((x\xE5\xC2-1)\xB9(x-1))", CM_EQ | CM_FORM },
    { "expand", "(sum)", "expand((x+1)^3)", CM_EQ | CM_FORM },
    { "factor", "(sum)", "factor(x\xE5\xC2-5x+6)", CM_OWN },
    { "cfactor", "(sum) with i", "cfactor(x\xE5\xC2+4)", CM_EQ | CM_FORM },
    { "partfrac", "(fraction)", "partfrac(1\xB9(x\xE5\xC2-1))", CM_EQ | CM_FORM },
    { "cpartfrac", "(fraction) with i", "cpartfrac(1\xB9(x\xE5\xC2+1))", CM_EQ | CM_FORM },
    { "together", "(sum), one fraction", "together(1\xB9x+1\xB9y)", CM_OWN },
    { "collect", "(sum,letter)", "collect(ax+bx+c,x)", CM_VAR | CM_EQ | CM_FORM },
    { "compsq", "(quadratic,letter)", "compsq(x\xE5\xC2+6x+1,x)", CM_OWN },
    { "subst", "(sum,x=value)", "subst(x\xE5\xC2+1,x=3)", CM_OWN },
    { "polydiv", "(top,bottom)", "polydiv(x^3+1,x-1)", CM_OWN },
    { "quo", "(top,bottom), quotient", "quo(x^3+1,x-1)", CM_OWN },
    { "rem", "(top,bottom), remainder", "rem(x^3+1,x-1)", CM_OWN },
    { "coeff", "(polynomial,letter,power)", "coeff((x+2)^5,x,3)", CM_VAR },
    { "degree", "(polynomial,letter)", "degree(x^4+x,x)", CM_VAR },
    { "numer", "(fraction)", "numer((x+1)\xB9y)", 0 },
    { "denom", "(fraction)", "denom((x+1)\xB9y)", 0 },
    { "propfrac", "(fraction), whole part first", "propfrac(x\xE5\xC2\xB9(x-1))", CM_EQ | CM_FORM },
    { "sqrfree", "(polynomial)", "sqrfree(x^3-3x+2)", CM_EQ | CM_FORM },
    { "texpand", "(sum), angles split up", "texpand(sin(2x))", CM_EQ | CM_FORM },
    { "tlin", "(sum), powers of sin to angles", "tlin(sin(x)\xE5\xC2)", CM_EQ | CM_FORM },
    { "tcollect", "(sum), sin and cos put together", "tcollect(sin(x)+cos(x))", CM_EQ | CM_FORM },
    { "trigcos", "(sum) with cos", "trigcos(sin(x)^4)", CM_EQ | CM_FORM },
    { "trigsin", "(sum) with sin", "trigsin(cos(x)^4)", CM_EQ | CM_FORM },
    { "trigtan", "(sum) with tan", "trigtan(sin(x)\xE5\xC2)", CM_EQ | CM_FORM },
    { "halftan", "(sum) with tan(x/2)", "halftan(sin(x))", CM_EQ | CM_FORM },
    { "trig2exp", "(sum) with e", "trig2exp(cos(x))", CM_EQ | CM_FORM },
    { "exp2trig", "(sum) with sin and cos", "exp2trig(exp(i*x))", CM_EQ | CM_FORM },
    { "hyp2exp", "(sum) with e", "hyp2exp(cosh(x))", CM_EQ | CM_FORM },
    { "logcombine", "(sum), one log", "logcombine(ln(x)+2ln(y))", CM_OWN },
    { "lnexpand", "(sum), logs split up", "lnexpand(ln(x\xE5\xC2y))", CM_EQ | CM_FORM },
    { "powexpand", "(sum), powers split up", "powexpand(2^(x+y))", CM_EQ | CM_FORM },
    { "pow2exp", "(sum), powers as e", "pow2exp(2^x)", CM_EQ | CM_FORM },
    { "resultant", "(p,q,letter)", "resultant(x\xE5\xC2-a,x-b,x)", CM_VAR },
    { "discriminant", "(polynomial,letter)", "discriminant(ax\xE5\xC2+bx+c,x)", CM_VAR },
    { "symb2poly", "(polynomial,letter)", "symb2poly(x\xE5\xC2+3,x)", CM_VAR },
    { "poly2symb", "(list,letter)", "poly2symb([1,0,3],x)", CM_VAR },
    { "interp", "(x list,y list)", "interp([0,1,2],[1,2,5])", 0 },
    { "lagrange", "(x list,y list,letter)", "lagrange([0,1,2],[1,2,5],x)", 0 },
    { "hermite", "(n), polynomial", "hermite(3)", 0 },
    { "legendre", "(n), polynomial", "legendre(3)", 0 },
    { "tchebyshev1", "(n), polynomial", "tchebyshev1(4)", 0 },
    { "tchebyshev2", "(n), polynomial", "tchebyshev2(3)", 0 },
    { "cyclotomic", "(n), polynomial", "cyclotomic(12)", 0 },
    { "solve", "(equation,letter)", "solve(x\xE5\xC2-x-6=0,x)", CM_VAR | CM_OWN },
    { "csolve", "(equation,letter), with i", "csolve(x\xE5\xC2+4=0,x)", CM_VAR | CM_OWN },
    { "nsolve", "(equation,letter,start)", "nsolve(cos(x)=x,x,1)", CM_VAR | CM_OWN },
    { "linsolve", "(equations,letters)", "linsolve([x+y=3,x-y=1],[x,y])", CM_VAR | CM_OWN },
    { "eliminate", "(equations,letters)", "eliminate([x=t+1,y=t\xE5\xC2],[t])", CM_VAR },
    { "proot", "(polynomial), decimals", "proot(x^3-2)", 0 },
    { "sturmab", "(polynomial,letter,from,to), roots there", "sturmab(x^3-x,x,-2,2)", CM_VAR },
    { "diff", "(sum,letter,times)", "diff(sin(x)\xE5\xC2,x)", CM_VAR | CM_OWN },
    { "integrate", "(sum,letter,from,to)", "integrate(x*exp(x),x)", CM_VAR | CM_OWN },
    { "limit", "(sum,letter,value,side)", "limit(sin(x)\xB9x,x,0)", CM_VAR | CM_OWN },
    { "series", "(sum,x=value,power)", "series(cos(x),x=0,6)", CM_VAR | CM_OWN },
    { "sum", "(term,letter,from,to)", "sum(k\xE5\xC2,k,1,n)", CM_VAR | CM_OWN },
    { "product", "(term,letter,from,to)", "product(k,k,1,5)", CM_VAR | CM_OWN },
    { "grad", "(sum,letters)", "grad(x\xE5\xC2y,[x,y])", CM_VAR | CM_OWN },
    { "hessian", "(sum,letters)", "hessian(x\xE5\xC2y,[x,y])", CM_VAR | CM_OWN },
    { "divergence", "(list,letters)", "divergence([x\xE5\xC2,xy],[x,y])", CM_VAR | CM_OWN },
    { "curl", "(list,letters)", "curl([y,-x,0],[x,y,z])", CM_VAR | CM_OWN },
    { "laplacian", "(sum,letters)", "laplacian(x\xE5\xC2+y\xE5\xC2,[x,y])", CM_VAR | CM_OWN },
    { "curvature", "(sum,letter)", "curvature(x\xE5\xC2,x)", CM_VAR },
    { "fMin", "(sum,letter), where it is least", "fMin(x\xE5\xC2-2x,x)", CM_VAR },
    { "fMax", "(sum,letter), where it is most", "fMax(2x-x\xE5\xC2,x)", CM_VAR },
    { "Gamma", "(value)", "Gamma(5)", 0 },
    { "desolve", "(equation,letter,function)", "desolve(y'+y=x,x,y)", CM_VAR | CM_OWN },
    { "rsolve", "(rule,u(n),u(0)=value)", "rsolve(u(n+1)=2u(n)+1,u(n),u(0)=1)", CM_OWN },
    { "laplace", "(sum,letter,new letter)", "laplace(exp(-2t),t,s)", CM_VAR | CM_OWN },
    { "ilaplace", "(sum,letter,new letter)", "ilaplace(1\xB9(s\xE5\xC2+1),s,t)", CM_VAR | CM_OWN },
    { "fseries", "(sum,letter,from,to,terms)", "fseries(x,x,-\xE6\x4F,\xE6\x4F,3)", CM_VAR | CM_OWN },
    { "fourier", "(sum,letter,new letter)", "fourier(exp(-abs(t)),t,w)", CM_VAR | CM_OWN },
    { "ztrans", "(term,letter,new letter)", "ztrans(2^n,n,z)", CM_VAR | CM_OWN },
    { "invztrans", "(sum,letter,new letter)", "invztrans(z\xB9(z-2),z,n)", CM_VAR | CM_OWN },
    { "det", "(matrix)", "det([[a,b],[c,d]])", CM_OWN },
    { "inverse", "(matrix)", "inverse([[1,2],[3,4]])", CM_OWN },
    { "transpose", "(matrix)", "transpose([[1,2],[3,4]])", CM_OWN },
    { "rref", "(matrix), row reduced", "rref([[1,2,3],[4,5,6]])", CM_OWN },
    { "rank", "(matrix)", "rank([[1,2],[2,4]])", CM_OWN },
    { "trace", "(matrix)", "trace([[1,2],[3,4]])", CM_OWN },
    { "eigenvalues", "(matrix)", "eigenvalues([[2,1],[1,2]])", CM_OWN },
    { "eigenvectors", "(matrix), in columns", "eigenvectors([[2,1],[1,2]])", CM_OWN },
    { "diagonalise", "(matrix), P and D", "diagonalise([[2,1],[1,2]])", CM_OWN },
    { "jordan", "(matrix), P and J", "jordan([[2,1],[0,2]])", CM_OWN },
    { "lu", "(matrix), P, L and U", "lu([[1,2],[3,4]])", CM_OWN },
    { "qr", "(matrix), Q and R", "qr([[1,2],[3,4]])", CM_OWN },
    { "charpoly", "(matrix,letter)", "charpoly([[1,2],[3,4]],x)", CM_OWN },
    { "ker", "(matrix), its kernel", "ker([[1,2],[2,4]])", 0 },
    { "image", "(matrix)", "image([[1,2],[2,4]])", 0 },
    { "dot", "(vector,vector)", "dot([1,2,3],[a,b,c])", CM_OWN },
    { "cross", "(vector,vector)", "cross([1,0,0],[0,1,0])", CM_OWN },
    { "norm", "(vector), its length", "norm([3,4])", CM_OWN },
    { "cholesky", "(matrix)", "cholesky([[4,2],[2,3]])", 0 },
    { "svd", "(matrix), decimals", "svd([[1,2],[3,4]])", 0 },
    { "hilbert", "(size)", "hilbert(3)", 0 },
    { "vandermonde", "(list)", "vandermonde([a,b,c])", 0 },
    { "idn", "(size), identity", "idn(3)", 0 },
    { "smod", "(a,m), remainder near 0", "smod(17,6)", 0 },
    { "isprime", "(number)", "isprime(97)", CM_OWN },
    { "ifactor", "(number)", "ifactor(360)", CM_OWN },
    { "nextprime", "(number)", "nextprime(100)", CM_OWN },
    { "prevprime", "(number)", "prevprime(100)", CM_OWN },
    { "ithprime", "(n), the nth prime", "ithprime(10)", 0 },
    { "gcd", "(a,b)", "gcd(84,30)", CM_OWN },
    { "lcm", "(a,b)", "lcm(12,18)", CM_OWN },
    { "mod", "(a,m), remainder", "mod(17,5)", CM_OWN },
    { "iquo", "(a,b), whole times", "iquo(17,5)", CM_OWN },
    { "powmod", "(a,n,m)", "powmod(3,100,7)", CM_OWN },
    { "invmod", "(a,m)", "invmod(3,11)", CM_OWN },
    { "egcd", "(a,b), extended Euclid", "egcd(84,30)", CM_OWN },
    { "idivis", "(number), divisors", "idivis(12)", CM_OWN },
    { "euler", "(number), Euler's phi", "euler(12)", CM_OWN },
    { "ichinrem", "([a,m],[b,n])", "ichinrem([2,3],[3,5])", CM_OWN },
    { "jacobi_symbol", "(a,n)", "jacobi_symbol(2,7)", 0 },
    { "comb", "(n,r)", "comb(5,2)", 0 },
    { "perm", "(n,r)", "perm(5,2)", 0 },
    { "factorial", "(n)", "factorial(5)", 0 },
    { "bernoulli", "(n)", "bernoulli(4)", 0 },
    { "dfc", "(number), continued fraction", "dfc(sqrt(2),5)", 0 },
    { "exact", "(decimal), a fraction", "exact(0.125)", CM_EQ | CM_FORM },
    { "evalf", "(sum,figures)", "evalf(sqrt(2),10)", CM_EQ | CM_FORM },
    { "re", "(complex number)", "re((1+i)\xE5\xC2)", 0 },
    { "im", "(complex number)", "im((1+i)\xE5\xC2)", 0 },
    { "conj", "(complex number)", "conj(2+3i)", 0 },
    { "arg", "(complex number)", "arg(1+i)", 0 },
    { "evalc", "(sum), as a+bi", "evalc(1\xB9(1+i))", CM_EQ | CM_FORM },
    { "abs", "(value), size", "abs(-3)", 0 },
    { "floor", "(value)", "floor(3.7)", 0 },
    { "ceil", "(value)", "ceil(3.2)", 0 },
    { "round", "(value,places)", "round(3.14159,2)", 0 },
    { "sign", "(value)", "sign(-3)", 0 },
    { "max", "(list)", "max([3,7,5])", 0 },
    { "min", "(list)", "min([3,7,5])", 0 },
    { "erf", "(value)", "erf(1)", 0 },
    { "Heaviside", "(value), a step at 0", "Heaviside(x)", 0 },
    { "piecewise", "(test,value,other value)", "piecewise(x<0,-x,x)", 0 },
    { "mean", "(list)", "mean([1,2,6])", 0 },
    { "median", "(list)", "median([1,2,6])", 0 },
    { "stddev", "(list)", "stddev([1,2,3])", 0 },
    { "variance", "(list)", "variance([1,2,3])", 0 },
    { "sort", "(list)", "sort([3,1,2])", 0 },
    { "makelist", "(rule,from,to)", "makelist(5,1,3)", 0 },
    { "seq", "(term,letter,from,to)", "seq(k\xE5\xC2,k,1,5)", CM_VAR },
    { "assume", "(letter > 0)", "assume(a>0)", CM_OWN },
};
int const cw_ncmds = sizeof cw_cmds / sizeof *cw_cmds;

char const *const cw_menus[MN_COUNT] = { "Algebra", "Solve", "Calculus", "Differential Equations", "Transforms", "Matrices and Vectors", "Whole Numbers", "Define and Assume" };
cw_item_t const cw_items[] = {
    { MN_ALG, "Simplify", "simplify(|)" },
    { MN_ALG, "Expand", "expand(|)" },
    { MN_ALG, "Factorise", "factor(|)" },
    { MN_ALG, "Factorise over C", "cfactor(|)" },
    { MN_ALG, "Partial Fractions", "partfrac(|)" },
    { MN_ALG, "Put a Value In", "subst(|,x=)" },
    { MN_ALG, "Collect Powers", "collect(|,x)" },
    { MN_ALG, "Complete the Square", "compsq(|,x)" },
    { MN_ALG, "One Fraction", "together(|)" },
    { MN_ALG, "Divide Polynomials", "polydiv(|,)" },
    { MN_ALG, "Split Up Angles", "texpand(|)" },
    { MN_ALG, "Powers to Angles", "tlin(|)" },
    { MN_ALG, "One Log", "logcombine(|)" },
    { MN_SOLVE, "Equation", "solve(|,x)" },
    { MN_SOLVE, "Inequality", "solve(|>0,x)" },
    { MN_SOLVE, "Equations Together", "solve([|,],[x,y])" },
    { MN_SOLVE, "Equation over C", "csolve(|,x)" },
    { MN_SOLVE, "Near a Value", "nsolve(|,x,1)" },
    { MN_CALC, "Derivative", "diff(|,x)" },
    { MN_CALC, "Second Derivative", "diff(|,x,2)" },
    { MN_CALC, "Partial Derivative", "diff(|,y)" },
    { MN_CALC, "Integral", "integrate(|,x)" },
    { MN_CALC, "Integral From To", "integrate(|,x,,)" },
    { MN_CALC, "Integral 0 to \x7F\x53", "integrate(|,x,0,\x7F\x53)" },
    { MN_CALC, "Limit", "limit(|,x,)" },
    { MN_CALC, "Limit From Above", "limit(|,x,,1)" },
    { MN_CALC, "Limit From Below", "limit(|,x,,-1)" },
    { MN_CALC, "Series", "series(|,x=0,5)" },
    { MN_CALC, "Sum", "sum(|,k,,)" },
    { MN_CALC, "Product", "product(|,k,,)" },
    { MN_DE, "First Order", "desolve(y'|,x,y)" },
    { MN_DE, "Second Order", "desolve(y''|,x,y)" },
    { MN_DE, "With Start Values", "desolve([y'|,y(0)=1],x,y)" },
    { MN_DE, "Recurrence u(n+1)", "rsolve(u(n+1)=|,u(n),u(0)=1)" },
    { MN_TRANS, "Laplace", "laplace(|,t,s)" },
    { MN_TRANS, "Inverse Laplace", "ilaplace(|,s,t)" },
    { MN_TRANS, "Fourier Series", "fseries(|,x,-\xE6\x4F,\xE6\x4F,3)" },
    { MN_TRANS, "Fourier Transform", "fourier(|,t,w)" },
    { MN_TRANS, "Z Transform", "ztrans(|,n,z)" },
    { MN_TRANS, "Inverse Z", "invztrans(|,z,n)" },
    { MN_MAT, "Matrix", "#M" },
    { MN_MAT, "Determinant", "det(|)" },
    { MN_MAT, "Inverse", "inverse(|)" },
    { MN_MAT, "Transpose", "transpose(|)" },
    { MN_MAT, "Row Reduce (rref)", "rref(|)" },
    { MN_MAT, "Rank", "rank(|)" },
    { MN_MAT, "Eigenvalues", "eigenvalues(|)" },
    { MN_MAT, "Eigenvectors", "eigenvectors(|)" },
    { MN_MAT, "Diagonalise", "diagonalise(|)" },
    { MN_MAT, "Jordan Form", "jordan(|)" },
    { MN_MAT, "LU", "lu(|)" },
    { MN_MAT, "QR", "qr(|)" },
    { MN_MAT, "Dot Product", "dot([|],[])" },
    { MN_MAT, "Cross Product", "cross([|],[])" },
    { MN_MAT, "Length of a Vector", "norm([|])" },
    { MN_NUM, "Is It Prime?", "isprime(|)" },
    { MN_NUM, "Prime Factors", "ifactor(|)" },
    { MN_NUM, "Next Prime", "nextprime(|)" },
    { MN_NUM, "Highest Common Factor", "gcd(|,)" },
    { MN_NUM, "Lowest Common Multiple", "lcm(|,)" },
    { MN_NUM, "Extended Euclid", "egcd(|,)" },
    { MN_NUM, "Remainder", "mod(|,)" },
    { MN_NUM, "Power, Remainder", "powmod(|,,)" },
    { MN_NUM, "Inverse modulo m", "invmod(|,)" },
    { MN_NUM, "Divisors", "idivis(|)" },
    { MN_NUM, "Euler's Phi", "euler(|)" },
    { MN_ASSUME, "A Letter's Value", "a=|" },
    { MN_ASSUME, "A Function", "f(x)=|" },
    { MN_ASSUME, "a > 0", "assume(|a>0)" },
    { MN_ASSUME, "n Whole Number", "assume(|n,integer)" },
};
int const cw_nitems = sizeof cw_items / sizeof *cw_items;

/* the rest of what giac works out: typed by name only */
static char const more[] =
    " Ci Ei Si LambertW Kronecker about acosh acot acsc asec asinh atan2 atanh augment basis betad betad_cdf betad_icdf binomial "
    "binomial_cdf binomial_icdf blockmatrix canonical_form cauchyd cauchyd_cdf cauchyd_icdf changebase chisquared chisquared_cdf "
    "chisquared_icdf coeffs col companion concat cond conique cosh cot csc content convert correlation count covariance czeros delcols "
    "delrows diag dim divis divisors divmod e2r egv egvl eigenvals eigenvects equal2diff erfc euler_mac_laurin eval even exbisector "
    "exp2pow expexpand expln2trig exponential_regression exponentiald exponentiald_cdf exponentiald_icdf factor_xn factors fcoeff "
    "fisherd fisherd_cdf fisherd_icdf float2rational flatten fourier_an fourier_bn fourier_cn frac frobenius_norm froot function_diff "
    "gammad gammad_cdf gammad_icdf gauss gbasis genpoly geometric geometric_cdf geometric_icdf getDenom getNum gramschmidt greduce "
    "hadamard has hessenberg ibasis ibpdv ibpu icontent id igamma_exp igcd iegcd indets iquorem iratrecon irem is_cycle is_permu "
    "is_polynomial kernel l1norm l2norm lcoeff ldegree left length lgcd lhs linear_regression linfnorm linspace list2mat lll lncollect "
    "logarithmic_regression lower lvar mat2list matpow member mid mods mult_c_conjugate mult_conjugate multinomial negbinomial "
    "negbinomial_cdf negbinomial_icdf newton nop nops normal normald normald_cdf normald_icdf normalize nprimes nrows ncols odd "
    "order_size pcar pcoeff peval pmin poisson poisson_cdf poisson_icdf polar2rectangular polygamma polynomial_regression potential "
    "power_regression powermod primpart ptayl q2a quorem r2e ranm rat_jordan ratnormal rectangular2polar residue reverse_rsolve revlist "
    "rhs roots row rotate rownorm colnorm maxnorm sec select shift similarity sin2costan sincos sinh snedecord snedecord_cdf "
    "snedecord_icdf split sq studentd studentd_cdf studentd_icdf sturm sturmseq suppress surd sylvester tabvar tan2sincos tan2cossin2 "
    "tan2sincos2 tanh taylor tcoeff tcollectsin total_degree tran trigexpand trigsimplify trunc tsimplify unapply uniformd uniformd_cdf "
    "uniformd_icdf valuation vpotential weibulld weibulld_cdf weibulld_icdf when zeros a2q acos2asin acos2atan asin2acos asin2atan "
    "atan2acos atan2asin atrig2ln cos2sintan halftan_hyp2exp rassembler_trigo ";
/* t: the i'th of them; NULL: how many there are */
int cw_more(char *t, int i)
{
    int n = 0;
    for(char const *p = more; (p = strchr(p, ' ')) && p[1]; p++) {
        if(t && n == i) { int k = (int)strcspn(p + 1, " "); if(k > 31) k = 31; memcpy(t, p + 1, (size_t)k); t[k] = 0; return k; }
        n++;
    }
    if(t) t[0] = 0;
    return n;
}
/* other spellings */
static char const *const same[][2] = {
    { "factorise", "factor" }, { "factorize", "factor" }, { "int", "integrate" }, { "integral", "integrate" }, { "lim", "limit" }, { "inv", "inverse" }, { "derivative", "diff" },
    { "dsolve", "desolve" }, { "fsolve", "nsolve" }, { "invlaplace", "ilaplace" }, { "hcf", "gcd" }, { "eigenvals", "eigenvalues" }, { "egvl", "eigenvalues" }, { "egv", "eigenvectors" },
    { "eigenvects", "eigenvectors" }, { "diagonalize", "diagonalise" }, { "crossproduct", "cross" }, { "dotprod", "dot" }, { "powermod", "powmod" }, { "irem", "mod" }, { "iegcd", "egcd" },
    { "taylor", "series" }, { "is_prime", "isprime" }, { "tran", "transpose" }, { "canonical_form", "compsq" }, { "lncollect", "logcombine" }, { "phi", "euler" } };
/* and the functions of every sum */
static char const plain[] = " sin cos tan asin acos atan ln log10 exp sqrt root logb surd ";

static bool fits(char const *t, int n, char const *name, bool exact)
{
    for(int i = 0; i < n; i++) {
        char a = t[i], b = name[i];
        if(!exact) { if(a >= 'A' && a <= 'Z') a += 32; if(b >= 'A' && b <= 'Z') b += 32; }
        if(a != b) return false;
    }
    return !name[n] || name[n] == ' ';
}
static char const *in_row(char const *row, char const *t, int n, bool exact)
{
    static char got[32];
    for(char const *p = row; (p = strchr(p, ' ')) && p[1]; p++) {
        if(!fits(t, n, p + 1, exact)) continue;
        memcpy(got, p + 1, (size_t)n);
        got[n] = 0;
        return got;
    }
    return NULL;
}
char const *cw_known(char const *t, int n, bool exact)
{
    if(n > 30) return NULL;
    for(unsigned i = 0; i < sizeof same / sizeof *same; i++) if(fits(t, n, same[i][0], exact)) return same[i][1];
    for(int i = 0; i < cw_ncmds; i++) if(fits(t, n, cw_cmds[i].name, exact)) return cw_cmds[i].name;
    char const *r = in_row(plain, t, n, exact);
    return r ? r : in_row(more, t, n, exact);
}
cw_cmd_t const *cw_cmd(char const *name)
{
    for(int i = 0; i < cw_ncmds; i++) if(!strcmp(name, cw_cmds[i].name)) return &cw_cmds[i];
    return NULL;
}
