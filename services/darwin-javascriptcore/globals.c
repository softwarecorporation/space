/* Host-side ROM generator: use upstream definitions, not the REPL's file,
   clock, timer and console bindings. No copy of the engine or ROM is tracked. */
#define main upstream_repl_generator
#include "mqjs_stdlib.c"
#undef main

static const JSPropDef globals[] = {
    JS_PROP_CLASS_DEF("Object", &js_object_class),
    JS_PROP_CLASS_DEF("Function", &js_function_class),
    JS_PROP_CLASS_DEF("Array", &js_array_class),
    JS_PROP_CLASS_DEF("Number", &js_number_class),
    JS_PROP_CLASS_DEF("String", &js_string_class),
    JS_PROP_CLASS_DEF("Boolean", &js_boolean_class),
    JS_PROP_CLASS_DEF("Math", &js_math_obj),
    JS_PROP_CLASS_DEF("Error", &js_error_class),
    JS_PROP_CLASS_DEF("SyntaxError", &js_syntax_error_class),
    JS_PROP_CLASS_DEF("TypeError", &js_type_error_class),
    JS_PROP_CLASS_DEF("ReferenceError", &js_reference_error_class),
    JS_PROP_CLASS_DEF("RangeError", &js_range_error_class),
    JS_PROP_CLASS_DEF("InternalError", &js_internal_error_class),
    JS_PROP_NULL_DEF("globalThis", 0),
    JS_PROP_UNDEFINED_DEF("undefined", 0),
    JS_PROP_DOUBLE_DEF("Infinity", 1.0 / 0.0, 0),
    JS_PROP_DOUBLE_DEF("NaN", NAN, 0),
    JS_PROP_END,
};

static const JSPropDef closures[] = {
    JS_CFUNC_SPECIAL_DEF("bound", 0, generic_params, js_function_bound),
    JS_CFUNC_SPECIAL_DEF("native", 0, generic_params, bridge_invoke),
    JS_PROP_END,
};

int main(int argc, char **argv) {
    return build_atoms("js_stdlib", globals, closures, argc, argv);
}
