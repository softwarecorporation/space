/* The corrected iphone-binutils conversions. ARM VFP converts the unsigned
 * word directly; softfp returns the result in r0[:r1], not VFP registers. */
double armfp_floatunsidf(unsigned n) { return (double)n; }
float armfp_floatunsisf(unsigned n) { return (float)n; }
