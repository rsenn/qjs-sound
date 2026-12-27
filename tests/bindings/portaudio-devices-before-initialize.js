// portaudio-devices-before-initialize: the device and host API lists are empty until Pa_Initialize
import * as pa from 'portaudio';
import * as tinytest from '../tinytest.js';

const { assert, eq, tests } = tinytest;

tests({
  'the lists are empty before Pa_Initialize'() {
    for(const list of [pa.devices, pa.hostApis]) {
      eq(0, list.length);
      eq(0, Object.keys(list).length);
      eq(undefined, list[0]);
    }
  },

  'an index past the end is undefined'() {
    pa.Pa_Initialize();

    for(const list of [pa.devices, pa.hostApis]) {
      eq(list.length, Object.keys(list).length);
      eq(undefined, list[list.length + 100]);
    }

    pa.Pa_Terminate();
  }
});
