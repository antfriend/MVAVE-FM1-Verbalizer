/* SPDX-License-Identifier: MIT */
/*
 * The engine as the page plays it. makeSynth() is the whole of it and runs in
 * three places: an audio worklet (its source is sent there as text), the page
 * itself where worklets are refused, and offline to render a WAV.
 */
function makeSynth(wasm) {
  const e = new WebAssembly.Instance(wasm).exports;
  e.init();
  const put = bytes => new Uint8Array(e.memory.buffer).set(bytes, e.io());
  return {
    e,
    /* { bytes?, call: [[name, ...args], ...] } */
    take(m) { if (m.bytes) put(m.bytes); for (const [name, ...args] of m.call) e[name](...args); },
    render(left, right) {
      for (let at = 0; at < left.length; at += 128) {
        const n = Math.min(128, left.length - at);
        e.render(n);
        left.set(new Float32Array(e.memory.buffer, e.channel(0), n), at);
        right.set(new Float32Array(e.memory.buffer, e.channel(1), n), at);
      }
    }
  };
}
const engineModule = () => engineModule.m ||= new WebAssembly.Module(Uint8Array.from(atob(ENGINE_WASM), c => c.charCodeAt(0)));

const audio = {
  ctx: null, node: null, port: null, waiting: [], onTick: () => {},
  send(m) { if (this.port) this.port(m); else this.waiting.push(m); },
  /* From a click or key: browsers start sound only then. */
  start() {
    if (this.ctx) { if (this.ctx.state !== 'running') this.ctx.resume(); return; }
    this.ctx = new (window.AudioContext || window.webkitAudioContext)({ sampleRate: 44100, latencyHint: 'interactive' });
    this.ctx.resume();
    this.open().catch(() => this.openPlain());
  },
  ready() { const w = this.waiting; this.waiting = []; w.forEach(m => this.send(m)); this.node.connect(this.ctx.destination); },
  async open() {
    const code = `const makeSynth=${makeSynth.toString()};
      registerProcessor('verbalizer',class extends AudioWorkletProcessor{
        constructor(o){super();this.s=makeSynth(new WebAssembly.Module(o.processorOptions.wasm));this.k=0;this.port.onmessage=m=>this.s.take(m.data);}
        process(_,[out]){this.s.render(out[0],out[1]||new Float32Array(out[0].length));if(!(++this.k%6))this.port.postMessage(this.s.e.tick());return true;}});`;
    const url = URL.createObjectURL(new Blob([code], { type: 'text/javascript' }));
    await this.ctx.audioWorklet.addModule(url);
    URL.revokeObjectURL(url);
    this.node = new AudioWorkletNode(this.ctx, 'verbalizer', { numberOfInputs: 0, outputChannelCount: [2], processorOptions: { wasm: Uint8Array.from(atob(ENGINE_WASM), c => c.charCodeAt(0)) } });
    this.node.port.onmessage = m => this.onTick(m.data);
    this.port = m => this.node.port.postMessage(m);
    this.ready();
  },
  openPlain() {
    const s = makeSynth(engineModule());
    this.node = this.ctx.createScriptProcessor(1024, 0, 2);
    this.node.onaudioprocess = ev => { s.render(ev.outputBuffer.getChannelData(0), ev.outputBuffer.getChannelData(1)); this.onTick(s.e.tick()); };
    this.port = m => s.take(m);
    this.ready();
  }
};

/* A song, `loops` times round and let ring, as a 16-bit stereo WAV. */
function songWav(pack, bytes, user, song, loops) {
  const s = makeSynth(engineModule()), body = Math.round(44100 * loops * song.bars * 240 / song.tempo), all = body + 44100 * 2;
  s.take({ bytes: pack, call: [['bank_load', pack.length], ['bank_select', user ? 1 : 0]] });
  s.take({ bytes, call: [['play']] });
  const l = new Float32Array(all), r = new Float32Array(all);
  s.render(l.subarray(0, body), r.subarray(0, body));
  s.e.stop();
  s.render(l.subarray(body), r.subarray(body));
  const v = new DataView(new ArrayBuffer(44 + all * 4)), text = (at, t) => [...t].forEach((c, i) => v.setUint8(at + i, c.charCodeAt(0)));
  text(0, 'RIFF'); v.setUint32(4, 36 + all * 4, true); text(8, 'WAVEfmt '); v.setUint32(16, 16, true); v.setUint16(20, 1, true); v.setUint16(22, 2, true);
  v.setUint32(24, 44100, true); v.setUint32(28, 176400, true); v.setUint16(32, 4, true); v.setUint16(34, 16, true); text(36, 'data'); v.setUint32(40, all * 4, true);
  for (let i = 0; i < all; i++) { v.setInt16(44 + i * 4, Math.max(-1, Math.min(1, l[i])) * 32767, true); v.setInt16(46 + i * 4, Math.max(-1, Math.min(1, r[i])) * 32767, true); }
  return new Uint8Array(v.buffer);
}
