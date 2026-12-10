/* The public NSValue and NSNumber fragile prefixes are just isa. Factories
 * box a signed int or binary32 into a concrete guest NSCFNumber, never into
 * the tail of a caller's fragile subclass. */
extern const struct cls foundation_boxed_number;
union number_value { int i; float f; unsigned bits; };
static id box_number(union number_value value,unsigned floating) {
    id obj=alloc((id)&foundation_boxed_number,0);
    if (!obj) return 0;
    unsigned *words=foundation_extra(obj)->words;
    words[0]=floating; words[1]=value.bits;
    return autorelease(obj,0);
}
static id from_int(id cls,const char *cmd,int n) { return box_number((union number_value){.i=n},0); }
static id from_float(id cls,const char *cmd,float n) { return box_number((union number_value){.f=n},1); }
static int as_int(id self,const char *cmd) {
    unsigned *w=foundation_extra(self)->words; union number_value v={.bits=w[1]};
    if (!w[0]) return v.i;
    if (!(v.f>=-2147483648.0f && v.f<2147483648.0f)) __builtin_trap();
    return (int)v.f;
}
static float as_float(id self,const char *cmd) {
    unsigned *w=foundation_extra(self)->words; union number_value v={.bits=w[1]};
    return w[0] ? v.f : (float)v.i;
}
LIST(number_factories,2,{"numberWithInt:","@12@0:4i8",(imp)from_int},{"numberWithFloat:","@12@0:4f8",(imp)from_float});
LIST(number_values,2,METHOD("intValue","i",as_int),METHOD("floatValue","f",as_float));
static const struct cls value_meta={&foundation_meta,&foundation_meta,"NSValue",0,0x4002,48};
const struct cls foundation_value={&value_meta,&foundation_object,"NSValue",0,0x4001,4};
static const struct cls number_meta={&foundation_meta,&value_meta,"NSNumber",0,0x4002,48,0,&number_factories};
const struct cls foundation_number={&number_meta,&foundation_value,"NSNumber",0,0x4001,4};
static const struct cls boxed_meta={&foundation_meta,&number_meta,"NSCFNumber",0,0x4002,48};
const struct cls foundation_boxed_number={&boxed_meta,&foundation_number,"NSCFNumber",0,0x4001,4,0,&number_values};
