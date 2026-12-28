/* what the files of the aubio binding share */
#ifndef AUBIO_COMMON_H
#define AUBIO_COMMON_H

#include <quickjs-compat.h>
#include <cutils.h>
#include <string.h>
#include "../../defines.h"
#include "../../js-runtime.h"
#include "../../js-typedarray.h"
#include "../../js-utils-c.h"
#include <aubio.h>

int
js_aubio_get_fvec_ptr(JSContext* ctx, JSValueConst val, float** pdata, uint32_t* plen);
char_t*
js_aubio_get_method(JSContext* ctx, int argc, JSValueConst argv[], char_t* buf, size_t buflen);

void js_aubio_notes_exports(JSContext*, JSModuleDef*);
int js_aubio_notes_init(JSContext*, JSModuleDef*);
void js_aubio_onset_exports(JSContext*, JSModuleDef*);
int js_aubio_onset_init(JSContext*, JSModuleDef*);
void js_aubio_pitch_exports(JSContext*, JSModuleDef*);
int js_aubio_pitch_init(JSContext*, JSModuleDef*);
void js_aubio_tempo_exports(JSContext*, JSModuleDef*);
int js_aubio_tempo_init(JSContext*, JSModuleDef*);

#endif /* AUBIO_COMMON_H */
