#import <JavaScriptCore/JavaScriptCore.h>
#include <stdio.h>

@protocol Operations <JSExport>
- (JSValue *)save:(JSValue *)fn underName:(NSString *)name;
- (void)signal:(JSValue *)error;
@end
static JSContext *context;
static JSValue *saved;
static unsigned calls, destroyed;

@interface Store : NSObject <Operations>
@end
@implementation Store
- (JSValue *)save:(JSValue *)fn underName:(NSString *)name {
    if (![name isEqualToString:@"shift"]) return nil;
    saved = [fn retain];
    ++calls;
    return [context evaluateScript:@"27"];
}
- (void)notExported { ++calls; }
- (void)signal:(JSValue *)error { if (!context.exception) context.exception = error; }
- (void)dealloc { ++destroyed; [super dealloc]; }
@end

static __attribute__((noinline)) void install(CGFloat offset) {
    context[@"measure"] = ^CGFloat(CGRect r) { return r.origin.x + r.size.height + offset; };
    context[@"same"] = ^BOOL(CGRect x, CGRect y) { return x.origin.y == y.size.width; };
}

int main(void) {
    Store *store = [Store new];
    context = [JSContext new];
    if (!store || !context) return 1;
    context[@"registry"] = store;
    context[@"again"] = store;
    [store release];
    if (context.exception || destroyed || [context[@"registry"] toObject] != store) return 2;
    Store *second = [Store new];
    context[@"second"] = second;
    [second release];
    context[@"word"] = @"shift";
    context.exception = [context evaluateScript:@"74"];
    JSValue *caught = [context evaluateScript:@"var caught=0; try { second.signal(89); } catch(e) { caught=e; } caught"];
    if ([caught toDouble] != 89 || [context.exception toDouble] != 74) return 11;
    context.exception = nil;
    JSValue *result = [context evaluateScript:@"registry === again && registry !== second && Object.getPrototypeOf(registry) === Object.getPrototypeOf(second) && !registry.hasOwnProperty('saveUnderName') && typeof registry.notExported === 'undefined' ? registry.saveUnderName(function(n){return n * 3;}, word) : -1"];
    if (context.exception || ![result isNumber] || [result toDouble] != 27 || calls != 1) return 3;
    context[@"triple"] = saved;
    [saved release];
    if ([[context evaluateScript:@"triple(14)"] toDouble] != 42 || context.exception) return 4;
    install(3.5);
    if (context.exception) return 5;
    result = [context evaluateScript:@"var r={x:2,y:7,width:5,height:11}; same(r,{x:0,y:1,width:7,height:4}) ? measure(r) : -1"];
    if (context.exception || [result toDouble] != 16.5) return 6;
    if (![[context evaluateScript:@"registry.saveUnderName(3, 4)"] isUndefined] || !context.exception || calls != 1) return 7;
    context.exception = nil;
    context[@"again"] = nil;
    if (![context[@"again"] isUndefined] || [context[@"registry"] toObject] != store) return 8;
    [context release];
    if (destroyed != 2) return 9;
    context = [JSContext new];
    if (!context || ![context[@"registry"] isUndefined]) return 10;
    [context release];
    return puts("JavaScriptCore native exports: PASS") < 0;
}
