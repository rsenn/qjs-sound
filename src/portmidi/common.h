/* what the files of the portmidi binding share */
#ifndef PORTMIDI_COMMON_H
#define PORTMIDI_COMMON_H

#include <quickjs-compat.h>
#include <cutils.h>
#include <string.h>
#include "../../defines.h"
#include "../../js-runtime.h"
#include "../../js-utils.h"
#include "../../js-utils-c.h"
#include <portmidi.h>
#include <porttime.h>

JSValue
js_portmidi_throw(JSContext* ctx, PmError err);
JSValue
js_pmdeviceinfo_wrap(JSContext* ctx, const PmDeviceInfo* info);

void js_portmidi_functions_exports(JSContext*, JSModuleDef*);
int js_portmidi_functions_init(JSContext*, JSModuleDef*);
void js_portmidi_stream_exports(JSContext*, JSModuleDef*);
int js_portmidi_stream_init(JSContext*, JSModuleDef*);
void js_portmidi_deviceinfo_exports(JSContext*, JSModuleDef*);
int js_portmidi_deviceinfo_init(JSContext*, JSModuleDef*);
void js_portmidi_devices_exports(JSContext*, JSModuleDef*);
int js_portmidi_devices_init(JSContext*, JSModuleDef*);

#endif /* PORTMIDI_COMMON_H */
