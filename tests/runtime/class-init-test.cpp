/* C++ host for qjsx::class_init: two contexts and two runtimes, each with a
   C module built by it. JS_FreeRuntime() asserts when a value was leaked */
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "js-utils.hpp"

#define CHECK(cond) \
  do { \
    if(!(cond)) { \
      std::fprintf(stderr, "%s:%d: failed: %s\n", __FILE__, __LINE__, #cond); \
      std::exit(1); \
    } \
  } while(0)

struct Node {
  int value;
};

static JSClassID gain_id, param_id;
static qjsx::class_group<Node> nodes;
static const JSClassDef gain_def = {"GainNode", qjsx::finalize<Node, gain_id>};
static const JSClassDef param_def = {"AudioParam"};

static JSValue
illegal_ctor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst* argv) {
  return JS_ThrowTypeError(ctx, "illegal constructor");
}

static JSValue
gain_ctor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst* argv) {
  return qjsx::wrap(ctx, new_target, gain_id, Node{42});
}

static JSValue
gain_value(JSContext* ctx, JSValueConst this_val) {
  Node* n;

  if(!(n = nodes.get2(ctx, this_val, "a node")))
    return JS_EXCEPTION;

  return JS_NewInt32(ctx, n->value);
}

static JSValue
answer(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv) {
  return JS_NewInt32(ctx, 1);
}

static const JSCFunctionListEntry node_funcs[] = {JS_PROP_INT32_DEF("inputs", 1, 0)};
static const JSCFunctionListEntry gain_funcs[] = {JS_CGETSET_DEF("value", gain_value, 0)};
static const JSCFunctionListEntry gain_statics[] = {JS_CFUNC_DEF("answer", 0, answer)};

static int
init(JSContext* ctx, JSModuleDef* m) {
  qjsx::class_init node(ctx, m, "AudioNode");
  auto is_node = [&](qjsx::class_init& c) { c.extends(node).group(nodes); };

  node.funcs(node_funcs).ctor(illegal_ctor, 0);

  if(!qjsx::class_init(ctx, m, gain_id, gain_def).apply(is_node).funcs(gain_funcs).ctor(gain_ctor, 1).statics(gain_statics))
    return -1;

  /* a class without a constructor */
  if(!qjsx::class_init(ctx, m, param_id, param_def))
    return -1;

  return node ? 0 : -1;
}

static const char script[] = "import { AudioNode, GainNode } from 'test';\n"
                             "class Sub extends GainNode {}\n"
                             "const g = new GainNode(), s = new Sub();\n"
                             "globalThis.result = [\n"
                             "  g instanceof GainNode, g instanceof AudioNode, s instanceof Sub,\n"
                             "  g.constructor === GainNode, GainNode.name, g.value, s.value,\n"
                             "  g.inputs, GainNode.answer(),\n"
                             "].join();\n";

static const char expected[] = "true,true,true,true,GainNode,42,42,1,1";

static void
run(JSContext* ctx) {
  JSModuleDef* m;
  JSContext* pending;
  JSValue ret, global, result;
  const char* str;

  CHECK((m = JS_NewCModule(ctx, "test", init)));
  JS_AddModuleExport(ctx, m, "AudioNode");
  JS_AddModuleExport(ctx, m, "GainNode");

  ret = JS_Eval(ctx, script, std::strlen(script), "test.js", JS_EVAL_TYPE_MODULE);
  CHECK(!JS_IsException(ret));
  JS_FreeValue(ctx, ret);

  while(JS_ExecutePendingJob(JS_GetRuntime(ctx), &pending) > 0) {
  }

  global = JS_GetGlobalObject(ctx);
  result = JS_GetPropertyStr(ctx, global, "result");
  CHECK((str = JS_ToCString(ctx, result)));

  if(std::strcmp(str, expected)) {
    std::fprintf(stderr, "result: %s\n", str);
    std::exit(1);
  }

  JS_FreeCString(ctx, str);
  JS_FreeValue(ctx, result);
  JS_FreeValue(ctx, global);
}

int
main() {
  JSRuntime *r1 = JS_NewRuntime(), *r2 = JS_NewRuntime();
  JSContext *a = JS_NewContext(r1), *b = JS_NewContext(r1), *c = JS_NewContext(r2);

  run(a);
  run(b);
  run(c);

  JS_FreeContext(a);
  JS_FreeContext(b);
  JS_FreeContext(c);
  JS_FreeRuntime(r1);
  JS_FreeRuntime(r2);
  std::puts("ok");
  return 0;
}
