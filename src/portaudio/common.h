/* what the files of the portaudio binding share */
#ifndef PORTAUDIO_COMMON_H
#define PORTAUDIO_COMMON_H

#include <quickjs-compat.h>
#include <cutils.h>
#include <string.h>
#include "../../defines.h"
#include "../../js-runtime.h"
#include "../../js-utils-c.h"
#include "../../js-typedarray.h"
#include <portaudio.h>

extern JSClassID js_padeviceinfo_class_id;
extern JSClassID js_hostapiinfo_class_id;

JSValue
js_portaudio_error(JSContext* ctx, PaError err);
JSValue
js_padeviceinfo_wrap(JSContext* ctx, JSValueConst proto, PaDeviceInfo info);
const char*
pa_hostapitype_name(PaHostApiTypeId id);
JSValue
js_hostapiinfo_wrap(JSContext* ctx, JSValueConst proto, PaHostApiInfo info);

void js_portaudio_functions_exports(JSContext*, JSModuleDef*);
int js_portaudio_functions_init(JSContext*, JSModuleDef*);
void js_portaudio_stream_exports(JSContext*, JSModuleDef*);
int js_portaudio_stream_init(JSContext*, JSModuleDef*);
void js_portaudio_deviceinfo_exports(JSContext*, JSModuleDef*);
int js_portaudio_deviceinfo_init(JSContext*, JSModuleDef*);
void js_portaudio_hostapiinfo_exports(JSContext*, JSModuleDef*);
int js_portaudio_hostapiinfo_init(JSContext*, JSModuleDef*);
void js_portaudio_collections_exports(JSContext*, JSModuleDef*);
int js_portaudio_collections_init(JSContext*, JSModuleDef*);

#endif /* PORTAUDIO_COMMON_H */
