/* oscillator, noise and constant source */
#include "common.hpp"

namespace lsjs {

JSClassID js_constantsourcenode_class_id;
JSClassID js_noisenode_class_id;
JSClassID js_oscillatornode_class_id;

/* ---------- OscillatorNode ---------- */

/* indexed by lab::OscillatorType */
static constexpr const char* oscillator_types[] = {
  nullptr, "sine", "fast-sine", "square", "sawtooth", "falling-sawtooth", "triangle",
};

JSValue
js_oscillator_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  return construct_node(ctx, new_target, argc, argv, "OscillatorNode", js_oscillatornode_class_id, [&](lab::AudioContext& ac, JSValueConst opts) -> std::shared_ptr<lab::OscillatorNode> {
    static const node_option<lab::OscillatorNode> options[] = {
      { "type", enum_option<lab::OscillatorNode, &lab::OscillatorNode::setType, oscillator_types> },
      { "frequency", param_option<lab::OscillatorNode, &lab::OscillatorNode::frequency> },
      { "detune", param_option<lab::OscillatorNode, &lab::OscillatorNode::detune> },
    };
    auto osc = std::make_shared<lab::OscillatorNode>(ac);

    return apply_options(ctx, opts, *osc, options) ? nullptr : osc;
  });
}

JSClassDef js_oscillatornode_class = {
  .class_name = "OscillatorNode",
  .finalizer = qjsx::finalize<JsAudioNode, js_oscillatornode_class_id>,
};

static const JSCFunctionListEntry js_oscillatornode_funcs[] = {
  JS_CGETSET_DEF("type", (get_enum<lab::OscillatorNode, &lab::OscillatorNode::type, oscillator_types>), (set_enum<lab::OscillatorNode, &lab::OscillatorNode::setType, oscillator_types>)),
  JS_CGETSET_DEF("frequency", (get_prop<lab::OscillatorNode, &lab::OscillatorNode::frequency>), NULL),
  JS_CGETSET_DEF("detune", (get_prop<lab::OscillatorNode, &lab::OscillatorNode::detune>), NULL),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "OscillatorNode", JS_PROP_CONFIGURABLE),
};

class_members_fn* const js_oscillatornode_members = class_members<js_oscillatornode_funcs>;

/* ---------- NoiseNode ---------- */

/* indexed by lab::NoiseNode::NoiseType */
static constexpr const char* noise_types[] = { "white", "pink", "brown" };

JSValue
js_noise_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  return construct_node(ctx, new_target, argc, argv, "NoiseNode", js_noisenode_class_id, [&](lab::AudioContext& ac, JSValueConst opts) -> std::shared_ptr<lab::NoiseNode> {
    static const node_option<lab::NoiseNode> options[] = {
      { "type", enum_option<lab::NoiseNode, &lab::NoiseNode::setType, noise_types> },
    };
    auto n = std::make_shared<lab::NoiseNode>(ac);

    return apply_options(ctx, opts, *n, options) ? nullptr : n;
  });
}

JSClassDef js_noisenode_class = {
  .class_name = "NoiseNode",
  .finalizer = qjsx::finalize<JsAudioNode, js_noisenode_class_id>,
};

static const JSCFunctionListEntry js_noisenode_funcs[] = {
  JS_CGETSET_DEF("type", (get_enum<lab::NoiseNode, &lab::NoiseNode::type, noise_types>), (set_enum<lab::NoiseNode, &lab::NoiseNode::setType, noise_types, true>)),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "NoiseNode", JS_PROP_CONFIGURABLE),
};

class_members_fn* const js_noisenode_members = class_members<js_noisenode_funcs>;

/* ---------- ConstantSourceNode ---------- */

JSValue
js_constantsource_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  return construct_node(ctx, new_target, argc, argv, "ConstantSourceNode", js_constantsourcenode_class_id, [&](lab::AudioContext& ac, JSValueConst opts) -> std::shared_ptr<lab::ConstantSourceNode> {
    static const node_option<lab::ConstantSourceNode> options[] = {
      { "offset",
        [](JSContext* ctx, JSValueConst value, lab::ConstantSourceNode& node) {
          if(param_option<lab::ConstantSourceNode, &lab::ConstantSourceNode::offset>(ctx, value, node))
            return -1;
          node.offset()->resetSmoothedValue();
          return 0;
        } },
    };
    auto cs = std::make_shared<lab::ConstantSourceNode>(ac);

    return apply_options(ctx, opts, *cs, options) ? nullptr : cs;
  });
}

JSClassDef js_constantsourcenode_class = {
  .class_name = "ConstantSourceNode",
  .finalizer = qjsx::finalize<JsAudioNode, js_constantsourcenode_class_id>,
};

static const JSCFunctionListEntry js_constantsourcenode_funcs[] = {
  JS_CGETSET_DEF("offset", (get_prop<lab::ConstantSourceNode, &lab::ConstantSourceNode::offset>), NULL),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "ConstantSourceNode", JS_PROP_CONFIGURABLE),
};

class_members_fn* const js_constantsourcenode_members = class_members<js_constantsourcenode_funcs>;

} // namespace lsjs
