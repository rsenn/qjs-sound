/* argument helpers the aubio classes share */
#include "common.h"

/* ---------- shared helpers ---------- */

/* aubio's smpl_t is float unless HAVE_AUBIO_DOUBLE is set, which this build
 * does not set, so Float32Array is the matching JS-side type. */

int
js_aubio_get_fvec_ptr(JSContext* ctx, JSValueConst val, float** pdata, uint32_t* plen) {
  BufferView view;

  if(js_typedarray_kind(ctx, val, TYPEDARRAY_FLOAT32, &view))
    return -1;

  *pdata = view.ptr;
  *plen = typedarray_size(view);
  return 0;
}

char_t*
js_aubio_get_method(JSContext* ctx, int argc, JSValueConst argv[], char_t* buf, size_t buflen) {
  if(argc > 0 && !JS_IsUndefined(argv[0])) {
    const char* str;

    if((str = JS_ToCString(ctx, argv[0]))) {
      strncpy(buf, str, buflen - 1);
      buf[buflen - 1] = '\0';
      JS_FreeCString(ctx, str);
      return buf;
    }
  }

  strncpy(buf, "default", buflen - 1);
  buf[buflen - 1] = '\0';
  return buf;
}
