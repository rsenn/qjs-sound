/*
 * web-modules.js - the real stk and sndobj bindings in a browser.
 *
 * The bindings are the same quickjs-stk.cpp and quickjs-sndobj.cpp that qjsm
 * loads, compiled into build/wasm/em-sound.js (`-DWASM_MODULES=ON`, see
 * wasm/CMakeLists.txt). Hand what `loadWasm()` returns to `loadModules()`.
 */

/* load the wasm build and return { stk, sndobj, rawwavePath }.
 *
 *   string  url  the em-sound.js script, default build/wasm/ next to lab/
 *
 * A module the build lacks is left out; a missing build rejects. The
 * wavetables the FM instruments read are embedded in the wasm, at the
 * path returned as `rawwavePath`. */
export async function loadWasm(url = new URL('../build/wasm/em-sound.js', import.meta.url).href) {
  if(!globalThis.createQjs)
    await new Promise((ok, fail) => {
      const s = document.createElement('script');

      s.src = url;
      s.onload = ok;
      s.onerror = () => fail(new Error(`cannot load ${url}: build it with -DWASM_MODULES=ON`));
      document.head.append(s);
    });

  const M = await globalThis.createQjs({ locateFile: f => new URL(f, url).href });
  const given = { rawwavePath: '/third_party/stk/rawwaves/' };

  /* nothing here writes into a mirrored array: skip comparing them on every call into C */
  M.qjsMirrorIn?.(false);

  for(const name of ['stk', 'sndobj'])
    try {
      given[name] = M.qjsLoad(name);
    } catch(e) {}

  return given;
}
