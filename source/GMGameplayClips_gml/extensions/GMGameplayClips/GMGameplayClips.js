// GMGameplayClips for HTML5: the same gameplay_clip_* functions as on the native platforms.
//
// The browser's own encoders are used (WebCodecs). Compressed packets stay in memory, and the MP4 file around them is made here, so the last
// seconds can be saved at any time. Browsers without WebCodecs get MediaRecorder instead (class Simple): clips work there, less exactly.
//
// extgen has no web target, so this file speaks extgen's wire format itself: the generated GML wrappers (scripts/GMGameplayClips_API) call the same
// external functions (__EXT_NATIVE__gameplay_clip_*). buffer_get_address() is the buffer's ArrayBuffer in a browser.
// The rules (checks, events, messages, time line) are those of source/src/core: keep them in step.
(function () {
    "use strict";

    var VERSION = "1.0.0", RATE = 48000;
    var OK = 0, NOT_SUPPORTED = -1, INVALID_ARGUMENT = -2, NOT_RUNNING = -3, ALREADY_RUNNING = -4, ALREADY_RECORDING = -5, NOT_RECORDING = -6,
        NOTHING_RECORDED = -7, ENCODER_FAILED = -8, FILE_FAILED = -9, FILE_NOT_FOUND = -10, GRAPHICS_FAILED = -11, CANCELLED = -12, BUSY = -13;
    var STARTED = 1, PROGRESS = 2, SAVED = 3, FAILED = 4, STOPPED = 5, SHARED = 6;
    var CODEC_EVENT = 1, TAG_ARRAY = 254, TAG_TYPED_STRUCT = 249;    // ExtensionCore's tags; the decoder's number in __GMGameplayClips_get_decoders

    function now() { return performance.now() * 1000; }    // microseconds, as everywhere here

    // ---- wire -------------------------------------------------------------------------------------------------------------

    var utf8enc = new TextEncoder(), utf8dec = new TextDecoder();
    function Reader(ab) { this.dv = new DataView(ab); this.u8 = new Uint8Array(ab); this.pos = 0; }
    var R = Reader.prototype;
    R.bool = function () { return this.dv.getUint8(this.pos++) !== 0; };
    R.i32 = function () { var v = this.dv.getInt32(this.pos, true); this.pos += 4; return v; };
    R.f64 = function () { var v = this.dv.getFloat64(this.pos, true); this.pos += 8; return v; };
    R.str = function () {
        var n = this.dv.getUint32(this.pos, true), s = utf8dec.decode(this.u8.subarray(this.pos + 4, this.pos + 4 + n));
        this.pos += n + 5;
        return s;
    };
    R.fn = function () { if (!this.bool()) return null; var h = this.u8.slice(this.pos, this.pos + 8); this.pos += 8; return new GMFunction(h); };
    R.opt = function (read, other) { return this.bool() ? read.call(this) : other; };

    function Writer() { this.bytes = []; }
    var W = Writer.prototype, f64buf = new DataView(new ArrayBuffer(8));
    W.u8 = function (v) { this.bytes.push(v & 255); };
    W.raw = function (a) { for (var i = 0; i < a.length; i++) this.bytes.push(a[i]); };
    W.bool = function (v) { this.u8(v ? 1 : 0); };
    W.u16 = function (v) { this.u8(v); this.u8(v >> 8); };
    W.i32 = function (v) { v |= 0; this.u8(v); this.u8(v >> 8); this.u8(v >> 16); this.u8(v >>> 24); };
    W.f64 = function (v) { f64buf.setFloat64(0, +v || 0, true); for (var i = 0; i < 8; i++) this.u8(f64buf.getUint8(i)); };
    W.str = function (s) { var b = utf8enc.encode(s == null ? "" : String(s)); this.i32(b.length); this.raw(b); this.u8(0); };
    function writeTo(ab, size, write) {
        var w = new Writer(), u8 = new Uint8Array(ab);
        write(w);
        if (w.bytes.length > Math.min(size, u8.length)) return -w.bytes.length;
        u8.set(w.bytes, 0);
        return w.bytes.length;
    }

    var queue = [];    // packets for ExtensionCore's dispatcher, which takes them every frame
    function GMFunction(handle) { this.handle = handle; }
    GMFunction.prototype.tell = function (e) {
        var w = new Writer();
        w.raw(this.handle); w.u8(1); w.u8(TAG_ARRAY); w.u16(1); w.u8(TAG_TYPED_STRUCT); w.i32(CODEC_EVENT);
        w.i32(e.type); w.i32(e.error || 0); w.str(String(e.message || "").slice(0, 2000)); w.str(e.path); w.f64(e.progress); w.f64(e.seconds); w.f64(e.bytes);
        w.i32(e.frames || 0); w.i32(e.width || 0); w.i32(e.height || 0);
        queue.push(w.bytes);
    };
    // The last event of a callback: GameMaker can forget the function after it
    GMFunction.prototype.end = function (e) {
        this.tell(e);
        var w = new Writer();
        w.raw(this.handle); w.u8(2);
        queue.push(w.bytes);
    };

    // ---- MP4 (as core/gc_mp4.cpp) ---------------------------------------------------------------------------------------------

    function Out() { this.b = new Uint8Array(4096); this.n = 0; }
    var O = Out.prototype;
    O.room = function (k) {
        if (this.n + k <= this.b.length) return;
        var b = new Uint8Array(Math.max(this.b.length * 2, this.n + k));
        b.set(this.b.subarray(0, this.n));
        this.b = b;
    };
    O.u8 = function (v) { this.room(1); this.b[this.n++] = v; };
    O.u16 = function (v) { this.u8(v >> 8 & 255); this.u8(v & 255); };
    O.u32 = function (v) { this.room(4); this.b[this.n++] = v >>> 24; this.b[this.n++] = v >>> 16 & 255; this.b[this.n++] = v >>> 8 & 255; this.b[this.n++] = v & 255; };
    O.u64 = function (v) { this.u32(Math.floor(v / 4294967296)); this.u32(v % 4294967296); };
    O.zero = function (k) { while (k-- > 0) this.u8(0); };
    O.text = function (s) { for (var i = 0; i < s.length; i++) this.u8(s.charCodeAt(i)); };
    O.raw = function (a) { this.room(a.length); this.b.set(a, this.n); this.n += a.length; };
    O.matrix = function () { [0x10000, 0, 0, 0, 0x10000, 0, 0, 0, 0x40000000].forEach(this.u32, this); };
    O.box = function (name, flags, fill) {
        var at = this.n;
        this.u32(0); this.text(name);
        if (flags != null) this.u32(flags);
        fill.call(this);
        new DataView(this.b.buffer).setUint32(at, this.n - at);
    };
    O.done = function () { return this.b.slice(0, this.n); };

    function ticks(us) { return Math.floor((us * 9 + 50) / 100); }
    function descriptor(o, tag, n) { o.u8(tag); o.u8(0x80); o.u8(0x80); o.u8(0x80); o.u8(n); }
    var PRIMARIES = { bt709: 1, bt470bg: 5, smpte170m: 6 }, TRANSFER = { bt709: 1, smpte170m: 6, "iec61966-2-1": 13 }, MATRIX = { bt709: 1, bt470bg: 5, smpte170m: 6 };

    // vs, ss: lists of { pts, size, key, at }
    function table(v, a, vs, ss) {
        var o = new Out(), v0 = ticks(vs[0].pts), last = ticks(1000000 / v.fps), length = ticks(vs[vs.length - 1].pts) - v0 + last, movie = Math.floor(length / 90);
        function track(video) {
            var list = video ? vs : ss, steps = [], media = 0, play = movie, skip = 0, empty = 0;
            list.forEach(function (s, i) {
                var d = i + 1 < list.length ? Math.max(1, video ? ticks(list[i + 1].pts) - ticks(s.pts) : list[i + 1].pts - s.pts) : video ? last : a.frame;
                steps.push(d);
                media += d;
            });
            if (!video) {
                // where in the sound the first picture is. The encoder's own silence at its start counts as sound
                skip = Math.floor(vs[0].pts * RATE / 1000000) + a.priming - list[0].pts;
                if (skip < 0) { empty = Math.floor(-skip * 1000 / RATE); skip = 0; }
                play = Math.min(Math.max(0, Math.floor((media - skip) * 1000 / RATE)), movie - empty);
            }
            o.box("trak", null, function () {
                o.box("tkhd", 3, function () {
                    o.u32(0); o.u32(0); o.u32(video ? 1 : 2); o.u32(0); o.u32(video ? movie : empty + play);
                    o.zero(8); o.u16(0); o.u16(video ? 0 : 1); o.u16(video ? 0 : 0x0100); o.u16(0); o.matrix();
                    o.u32(video ? v.width * 65536 : 0); o.u32(video ? v.height * 65536 : 0);
                });
                o.box("edts", null, function () {
                    o.box("elst", 0, function () {
                        o.u32(empty ? 2 : 1);
                        if (empty) { o.u32(empty); o.u32(0xFFFFFFFF); o.u32(0x10000); }
                        o.u32(play); o.u32(skip); o.u32(0x10000);
                    });
                });
                o.box("mdia", null, function () {
                    o.box("mdhd", 0x01000000, function () { o.u64(0); o.u64(0); o.u32(video ? 90000 : RATE); o.u64(media); o.u16(0x55C4); o.u16(0); });
                    o.box("hdlr", 0, function () { o.u32(0); o.text(video ? "vide" : "soun"); o.zero(12); o.text(video ? "Vide" : "Soun"); o.u8(0); });
                    o.box("minf", null, function () {
                        if (video) o.box("vmhd", 1, function () { o.zero(8); });
                        else o.box("smhd", 0, function () { o.zero(4); });
                        o.box("dinf", null, function () { o.box("dref", 0, function () { o.u32(1); o.box("url ", 1, function () { }); }); });
                        o.box("stbl", null, function () { samples(video, list, steps); });
                    });
                });
            });
        }
        function samples(video, list, steps) {
            o.box("stsd", 0, function () {
                o.u32(1);
                if (video) o.box(v.codec === "h264" ? "avc1" : "vp09", null, function () {
                    o.zero(6); o.u16(1); o.zero(16); o.u16(v.width); o.u16(v.height); o.u32(0x480000); o.u32(0x480000); o.u32(0); o.u16(1); o.zero(32); o.u16(24); o.u16(0xFFFF);
                    if (v.codec === "h264") o.box("avcC", null, function () { o.raw(v.config); });
                    else o.box("vpcC", 0x01000000, function () { o.u8(0); o.u8(41); o.u8(0x82); o.u8(v.colour[0]); o.u8(v.colour[1]); o.u8(v.colour[2]); o.u16(0); });
                    o.box("colr", null, function () { o.text("nclx"); o.u16(v.colour[0]); o.u16(v.colour[1]); o.u16(v.colour[2]); o.u8(v.colour[3]); });
                    o.box("pasp", null, function () { o.u32(1); o.u32(1); });
                });
                else o.box(a.codec === "aac" ? "mp4a" : "Opus", null, function () {
                    o.zero(6); o.u16(1); o.zero(8); o.u16(2); o.u16(16); o.zero(4); o.u32(RATE * 65536);
                    if (a.codec === "aac") o.box("esds", 0, function () {
                        var n = a.config.length;
                        descriptor(o, 3, 3 + 5 + 13 + 5 + n + 5 + 1); o.u16(2); o.u8(0);
                        descriptor(o, 4, 13 + 5 + n); o.u8(0x40); o.u8(0x15); o.zero(3); o.u32(128000); o.u32(128000);
                        descriptor(o, 5, n); o.raw(a.config);
                        descriptor(o, 6, 1); o.u8(2);
                    });
                    else o.box("dOps", null, function () { o.u8(0); o.u8(2); o.u16(a.priming); o.u32(RATE); o.u16(0); o.u8(0); });
                });
            });
            o.box("stts", 0, function () {
                var runs = [];
                steps.forEach(function (d) { if (runs.length && runs[runs.length - 1][1] === d) runs[runs.length - 1][0]++; else runs.push([1, d]); });
                o.u32(runs.length);
                runs.forEach(function (r) { o.u32(r[0]); o.u32(r[1]); });
            });
            if (video) o.box("stss", 0, function () {
                var keys = [];
                list.forEach(function (s, i) { if (s.key) keys.push(i + 1); });
                o.u32(keys.length);
                keys.forEach(o.u32, o);
            });
            // samples of one track that lie side by side are a chunk
            var chunks = [], end = -1;
            list.forEach(function (s) {
                if (s.at !== end) chunks.push([s.at, 0]);
                chunks[chunks.length - 1][1]++;
                end = s.at + s.size;
            });
            o.box("stsc", 0, function () {
                var runs = [], was = 0;
                chunks.forEach(function (c, i) { if (c[1] !== was) { was = c[1]; runs.push([i + 1, was]); } });
                o.u32(runs.length);
                runs.forEach(function (r) { o.u32(r[0]); o.u32(r[1]); o.u32(1); });
            });
            o.box("stsz", 0, function () { o.u32(0); o.u32(list.length); list.forEach(function (s) { o.u32(s.size); }); });
            o.box("co64", 0, function () { o.u32(chunks.length); chunks.forEach(function (c) { o.u64(c[0]); }); });
        }
        o.box("moov", null, function () {
            o.box("mvhd", 0, function () { o.u32(0); o.u32(0); o.u32(1000); o.u32(movie); o.u32(0x10000); o.u16(0x0100); o.zero(10); o.matrix(); o.zero(24); o.u32(3); });
            track(true);
            if (ss.length) track(false);
        });
        return o.done();
    }

    // One file: facts about the packets, and their bytes in pieces that the browser may put on disk
    function Mp4(v, a) { this.v = v; this.a = a; this.vs = []; this.ss = []; this.at = 0; this.parts = []; this.loose = []; this.looseBytes = 0; }
    Mp4.prototype.add = function (p) {
        (p.video ? this.vs : this.ss).push({ pts: p.pts, size: p.data.length, key: p.key, at: this.at });
        this.at += p.data.length;
        this.loose.push(p.data);
        this.looseBytes += p.data.length;
        if (this.looseBytes > 4194304) { this.parts.push(new Blob(this.loose)); this.loose = []; this.looseBytes = 0; }
    };
    Mp4.prototype.seconds = function () { var l = this.vs; return l.length ? (l[l.length - 1].pts - l[0].pts) / 1e6 + 1 / this.v.fps : 0; };
    Mp4.prototype.finish = function () {
        var o = new Out(), me = this;
        o.box("ftyp", null, function () { o.text("isom"); o.u32(512); o.text("isomiso2avc1mp41"); });
        // the table's size depends only on how the samples lie, not on where: measure, then place them
        var front = o.n + table(this.v, this.a, this.vs, this.ss).length + 16;
        this.vs.concat(this.ss).forEach(function (s) { s.at += front; });
        o.raw(table(this.v, this.a, this.vs, this.ss));
        o.u32(1); o.text("mdat"); o.u64(me.at + 16);
        return new Blob([o.done()].concat(this.parts, this.loose), { type: "video/mp4" });
    };

    // ---- the game's sound ------------------------------------------------------------------------------------------------------
    // Everything the game connects to its loudspeakers is also connected to a node of ours. No microphone, no other page

    var tap = { ctx: null, bus: null, sink: null, node: null, loading: false };
    var connect = window.AudioNode && AudioNode.prototype.connect, disconnect = window.AudioNode && AudioNode.prototype.disconnect;
    if (connect) {
        AudioNode.prototype.connect = function (to) {
            var r = connect.apply(this, arguments), c = this.context;
            if (to === c.destination && !(window.OfflineAudioContext && c instanceof OfflineAudioContext)) {
                try {
                    tapBus(c);
                    connect.call(this, tap.bus);
                } catch (e) { }
            }
            return r;
        };
        AudioNode.prototype.disconnect = function (to) {
            if (to && tap.bus && to === this.context.destination) try { disconnect.call(this, tap.bus); } catch (e) { }
            return disconnect.apply(this, arguments);
        };
    }
    function tapBus(c) {
        if (tap.ctx === c) return;
        tapFree();
        tap.ctx = c; tap.bus = c.createGain(); tap.bus.channelCount = 2; tap.bus.channelCountMode = "explicit";
        if (tap.sink) tapOn();
    }
    // GameMaker connects its main volume before it loads the extensions' files. That node is a global variable of the page
    function tapEarlier() {
        if (tap.ctx || !connect || !window.GainNode) return;
        Object.getOwnPropertyNames(window).forEach(function (k) {
            try {
                var d = Object.getOwnPropertyDescriptor(window, k), n = d && d.value, c = n instanceof GainNode && n.context;
                if (!c || (window.OfflineAudioContext && c instanceof OfflineAudioContext)) return;
                tapBus(c);
                connect.call(n, tap.bus);
            } catch (e) { }
        });
    }
    tapEarlier();
    function tapFree() {
        if (tap.node) { try { disconnect.call(tap.bus, tap.node); disconnect.call(tap.node); } catch (e) { } if (tap.node.port) tap.node.port.onmessage = null; }
        tap.node = null;
    }
    var WORKLET = "registerProcessor('gmgameplayclips',class extends AudioWorkletProcessor{constructor(){super();this.n=0;this.l=new Float32Array(1024);this.r=new Float32Array(1024)}" +
        "process(i){const a=i[0]&&i[0][0],b=i[0]&&i[0][1]||a;if(!this.n)this.t=currentTime;if(a){this.l.set(a,this.n);this.r.set(b,this.n)}else{this.l.fill(0,this.n,this.n+128);this.r.fill(0,this.n,this.n+128)}" +
        "this.n+=128;if(this.n===1024){this.port.postMessage([this.t,this.l,this.r],[this.l.buffer,this.r.buffer]);this.l=new Float32Array(1024);this.r=new Float32Array(1024);this.n=0}return true}})";
    function tapOn() {    // tap.sink(when, left, right, rate) gets the sound from now on
        tapEarlier();
        var c = tap.ctx;
        if (!c || tap.node || tap.loading) return;
        function use(node) {
            var quiet = c.createGain();    // a node only works when it leads to the loudspeakers
            quiet.gain.value = 0;
            tap.node = node;
            connect.call(tap.bus, node);
            connect.call(node, quiet);
            connect.call(quiet, c.destination);
        }
        function give(t, l, r) { if (tap.sink) tap.sink(now() - (c.currentTime - t) * 1e6, l, r, c.sampleRate); }
        function old() {
            var p = c.createScriptProcessor(1024, 2, 2);
            p.onaudioprocess = function (e) { give(c.currentTime - 1024 / c.sampleRate, e.inputBuffer.getChannelData(0).slice(), e.inputBuffer.getChannelData(1).slice()); };
            use(p);
        }
        if (!c.audioWorklet || !window.AudioWorkletNode) { old(); return; }
        tap.loading = true;
        var url = URL.createObjectURL(new Blob([WORKLET], { type: "text/javascript" }));
        (c.gmgcLoaded || (c.gmgcLoaded = c.audioWorklet.addModule(url))).then(function () {
            tap.loading = false;
            if (c !== tap.ctx || !tap.sink) return;
            var n = new AudioWorkletNode(c, "gmgameplayclips", { channelCount: 2, channelCountMode: "explicit" });
            n.port.onmessage = function (e) { give(e.data[0], e.data[1], e.data[2]); };
            use(n);
        }).catch(function () { tap.loading = false; if (c === tap.ctx && tap.sink) old(); });
    }

    // Puts the sound on the video's time line; what is missing is silence. 4 seconds, 48000 stereo
    function SoundLine() { this.l = new Float32Array(RATE * 4); this.r = new Float32Array(RATE * 4); this.next = null; this.off = 0; this.host = null; this.clip = 0; this.frac = 0; this.end = 0; }
    SoundLine.prototype.anchor = function (host, clip) { this.host = host; this.clip = clip; this.next = null; };
    SoundLine.prototype.pause = function () { this.host = null; };
    SoundLine.prototype.write = function (when, l, r, rate) {
        if (this.host === null) return;
        if (rate !== RATE) {
            var n = Math.round(l.length * RATE / rate), k = l.length / n;
            l = stretch(l, n, k); r = stretch(r, n, k);
        }
        var want = this.clip + (when - this.host) * RATE / 1e6;
        if (this.next === null || Math.abs(want - this.next) > 12000) { this.next = Math.round(want); this.off = this.heard = 0; this.settled = false; }
        // pieces come in bursts, so one alone says little: the mean of the first 0.4 seconds, then a slow smoothing, and one step when it is too far off
        this.heard += l.length;
        this.off += (want - this.next - this.off) * Math.max(l.length / this.heard, 0.04);
        if (this.heard > RATE * 0.4) {
            if (Math.abs(this.off) > (this.settled ? 960 : 240)) { this.next += Math.round(this.off); this.off = this.heard = 0; }
            this.settled = true;
        }
        for (var i = 0, at = this.next, z = this.l.length; i < l.length; i++, at++) {
            if (at < this.clip) continue;
            var a = at % z;
            this.l[a] = l[i]; this.r[a] = r[i];
        }
        this.next += l.length;
    };
    SoundLine.prototype.read = function (at, n) {    // both sides, one after the other; afterwards that piece is silent again
        var o = new Float32Array(n * 2), z = this.l.length;
        for (var i = 0; i < n; i++) { var a = (at + i) % z; o[i] = this.l[a]; o[n + i] = this.r[a]; this.l[a] = this.r[a] = 0; }
        return o;
    };
    function stretch(s, n, k) {
        var o = new Float32Array(n), z = s.length - 1;
        for (var i = 0; i < n; i++) { var x = i * k, j = Math.min(z, x | 0), b = s[j], c = s[Math.min(z, j + 1)], p = s[Math.max(0, j - 1)], q = s[Math.min(z, j + 2)], f = x - j;
            o[i] = b + 0.5 * f * (c - p + f * (2 * p - 5 * b + 4 * c - q + f * (3 * (b - c) + q - p))); }
        return o;
    }

    // ---- which encoders this browser has ------------------------------------------------------------------------------------------

    var can = { ready: false, video: "", sound: "", hardware: false, simple: "" };
    function avcName(w, h, fps) {
        var mb = Math.ceil(w / 16) * Math.ceil(h / 16), s = mb * fps;
        return "avc1.4d00" + (mb <= 3600 && s <= 108000 ? "1f" : mb <= 8192 && s <= 245760 ? "28" : mb <= 8704 && s <= 522240 ? "2a" : s <= 983040 ? "33" : "34");
    }
    function videoConfig(codec, s, choice) {
        var c = { codec: codec === "h264" ? avcName(s.width, s.height, s.fps) : "vp09.00.41.08.01.01.01.01.00", width: s.width, height: s.height, bitrate: s.bitrate, framerate: s.fps, latencyMode: "realtime" };
        if (codec === "h264") c.avc = { format: "avc" };
        if (choice === 1) c.hardwareAcceleration = "prefer-hardware";
        if (choice === 2) c.hardwareAcceleration = "prefer-software";
        return c;
    }
    var SOUNDS = { aac: { codec: "mp4a.40.2", sampleRate: RATE, numberOfChannels: 2, bitrate: 128000, aac: { format: "aac" } }, opus: { codec: "opus", sampleRate: RATE, numberOfChannels: 2, bitrate: 128000 } };
    (function () {
        var M = window.MediaRecorder;
        if (M && HTMLCanvasElement.prototype.captureStream)
            ["video/mp4;codecs=avc1.4d0028,mp4a.40.2", "video/mp4;codecs=avc1.42e01f,mp4a.40.2", "video/mp4", "video/webm;codecs=vp9,opus", "video/webm;codecs=vp8,opus", "video/webm"].some(function (t) {
                if (M.isTypeSupported(t)) can.simple = t;
                return can.simple;
            });
        if (!window.VideoEncoder || !window.VideoFrame) { can.ready = true; return; }
        can.video = "h264";    // until the browser has answered, which takes a moment
        var t = { width: 1280, height: 720, fps: 30, bitrate: 4000000 };
        function ask(E, c) { return E ? E.isConfigSupported(c).then(function (r) { return !!r.supported; }, function () { return false; }) : Promise.resolve(false); }
        Promise.all([ask(VideoEncoder, videoConfig("h264", t, 0)), ask(VideoEncoder, videoConfig("vp9", t, 0)), ask(window.AudioEncoder, SOUNDS.aac), ask(window.AudioEncoder, SOUNDS.opus),
            ask(VideoEncoder, videoConfig("h264", t, 1)), ask(VideoEncoder, videoConfig("vp9", t, 1))]).then(function (r) {
            can.video = r[0] ? "h264" : r[1] ? "vp9" : "";
            can.sound = r[2] && can.video === "h264" ? "aac" : r[3] ? "opus" : r[2] ? "aac" : "";
            can.hardware = can.video === "h264" ? r[4] : r[5];
            can.ready = true;
        });
    })();
    function simple() { return !can.video || window.GMGameplayClipsSimple === true; }    // the switch is for tests
    function supported() { return simple() ? !!can.simple : true; }

    // ---- the game's picture ------------------------------------------------------------------------------------------------------

    function gameCanvas() { return document.getElementById("canvas") || document.querySelector("canvas"); }
    function glOf() { var c = gameCanvas(); return c && (c.getContext("webgl2") || c.getContext("webgl")); }
    // The part of w x h where a picture of this shape goes: bars when the shapes differ by more than 2 %
    function fit(sw, sh, w, h) {
        var s = sw * h / (sh * w), b = { x: 0, y: 0, w: w, h: h };
        if (s > 1.02) { b.h = Math.round(h / s); b.y = (h - b.h) / 2; } else if (s < 0.98) { b.w = Math.round(w * s); b.x = (w - b.w) / 2; }
        return b;
    }

    // Surfaces come back from the graphics card one frame later: then it is ready and nobody waits for it
    function Readback() { this.slots = []; this.waiting = []; this.fbo = null; this.gl = null; }
    Readback.prototype.take = function (w, h, pts) {
        var gl = this.gl = glOf(), me = this;
        if (!gl) return false;
        if (this.waiting.length > 2) this.poll();
        var s = this.slots.pop() || { tex: gl.createTexture(), w: 0, h: 0 }, bound = gl.getParameter(gl.TEXTURE_BINDING_2D);
        gl.bindTexture(gl.TEXTURE_2D, s.tex);
        if (s.w !== w || s.h !== h) {
            gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, w, h, 0, gl.RGBA, gl.UNSIGNED_BYTE, null);
            [[gl.TEXTURE_MIN_FILTER, gl.NEAREST], [gl.TEXTURE_MAG_FILTER, gl.NEAREST], [gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE], [gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE]].forEach(function (p) { gl.texParameteri(gl.TEXTURE_2D, p[0], p[1]); });
            s.w = w; s.h = h;
        }
        gl.copyTexSubImage2D(gl.TEXTURE_2D, 0, 0, 0, 0, 0, w, h);
        gl.bindTexture(gl.TEXTURE_2D, bound);
        s.pts = pts;
        me.waiting.push(s);
        return true;
    };
    Readback.prototype.poll = function () {
        var gl = this.gl, me = this;
        if (!this.waiting.length) return;
        var bound = gl.getParameter(gl.FRAMEBUFFER_BINDING);
        if (!this.fbo) this.fbo = gl.createFramebuffer();
        gl.bindFramebuffer(gl.FRAMEBUFFER, this.fbo);
        this.waiting.splice(0).forEach(function (s) {
            var d = new Uint8Array(s.w * s.h * 4);
            gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, s.tex, 0);
            gl.readPixels(0, 0, s.w, s.h, gl.RGBA, gl.UNSIGNED_BYTE, d);
            me.slots.push(s);
            me.sink(d, s.w, s.h, s.pts);
        });
        gl.bindFramebuffer(gl.FRAMEBUFFER, bound);
    };
    Readback.prototype.free = function () {
        var gl = this.gl;
        this.slots.concat(this.waiting).forEach(function (s) { gl.deleteTexture(s.tex); });
        if (this.fbo) gl.deleteFramebuffer(this.fbo);
        this.slots = []; this.waiting = []; this.fbo = null;
    };
    Readback.prototype.memory = function () { return this.slots.concat(this.waiting).reduce(function (n, s) { return n + s.w * s.h * 4; }, 0); };

    // ---- clips in memory ----------------------------------------------------------------------------------------------------------

    var files = {};    // path -> { blob, url }
    function forget(path) { var f = files[path]; if (f && f.url) URL.revokeObjectURL(f.url); delete files[path]; }
    function keep(path, blob) { forget(path); files[path] = { blob: blob, url: "" }; }
    function urlOf(path) { var f = files[path]; if (!f) return ""; if (!f.url) f.url = URL.createObjectURL(f.blob); return f.url; }

    // video_open puts the game's folder in front of every address it doesn't know, also in front of "blob:". For our own clips that is taken away again
    var letIn = false;
    function letVideosIn() {
        var d = window.HTMLMediaElement && Object.getOwnPropertyDescriptor(HTMLMediaElement.prototype, "src");
        if (letIn || !d || !d.set) return;
        letIn = true;
        Object.defineProperty(HTMLMediaElement.prototype, "src", { configurable: true, enumerable: d.enumerable, get: d.get, set: function (v) {
            var s = String(v), at = s.indexOf("blob:"), url = at > 0 ? s.slice(at) : "";
            if (url && Object.keys(files).some(function (p) { return files[p].url === url; })) v = url;
            d.set.call(this, v);
        } });
    }

    // ---- what both recorders share ---------------------------------------------------------------------------------------------------

    function mean(was, v) { return was === 0 ? v : was + (v - was) * 0.05; }
    function Base(o, cb) {
        this.o = o; this.cb = cb; this.w = o.width; this.h = o.height; this.fps = o.fps; this.bitrate = o.bitrate;
        this.step = 1e6 / o.fps; this.paused = false; this.stopped = false; this.dead = false; this.last = -1; this.host0 = -1; this.clip0 = 0; this.lastHost = 0; this.pts = 0; this.lastDue = 0; this.frame = 0;
        this.captured = 0; this.encoded = 0; this.dropped = 0; this.captureUs = 0; this.encodeUs = 0; this.name = ""; this.hardware = false; this.soundOn = false; this.soundMessage = "";
        this.rec = null; this.started = false;
    }
    Base.prototype.running = function () { return !this.stopped && !this.dead; };
    Base.prototype.lastPts = function () { return this.last < 0 ? -1 : Math.floor(this.last * this.step + 0.5); };
    Base.prototype.due = function (sw, sh, screen) {
        var t = now(), c;
        if (this.paused || !this.running()) return 0;
        if (screen) { c = gameCanvas(); if (!c) return 0; sw = c.width; sh = c.height; }
        if (sw < 16 || sh < 16) return 0;
        if (!this.w) {
            var k = Math.min(1, 720 / Math.min(sw, sh)), round = function (v) { return Math.max(64, Math.min(3840, Math.floor(v / 16 + 0.5) * 16)); };
            this.w = round(sw * k); this.h = round(sh * k);
        }
        if (!this.bitrate) this.bitrate = Math.floor(Math.max(300000, this.w * this.h * 30 * Math.pow(this.fps / 30, 0.6) * [0.072, 0.145, 0.29][this.o.quality]));
        if (this.host0 < 0 || t - this.lastHost > 1000000) {    // the first picture, or the game stood still
            this.clip0 = this.last < 0 ? 0 : Math.floor((this.last + 1) * this.step);
            this.host0 = t;
            this.frame = 0;
            this.anchored(t);
        }
        // pictures lie on a fixed grid: steady steps also when the game's own frames come a little early or late. The rule is explained in gc_recorder.cpp
        if (this.lastDue > 0 && t - this.lastDue < 500000) this.frame = mean(this.frame, (t - this.lastDue) / this.step);
        this.lastDue = t;
        var off = (this.clip0 + t - this.host0) / this.step - (this.last + 1);
        if (this.last >= 0 && off < (this.frame > 0.75 ? -0.7 : -this.frame / 2)) return 0;
        this.last += 1 + (off > (this.frame > 0.75 ? 0.7 : 0.5) ? Math.floor(off + 0.5) : 0);
        this.pts = this.lastPts();
        this.lastHost = t;
        this.screen = screen; this.sw = sw; this.sh = sh;
        return screen ? 3 : this.surfaces;
    };
    Base.prototype.pause = function (on) {
        if (on === this.paused) return;
        this.paused = on;
        if (!on && this.host0 >= 0) this.lastHost = now() - 2000000;    // the next picture sets a new start, right behind the last one
        this.pausing(on);
    };
    // The window's picture in the video's size
    Base.prototype.paint = function () {
        var c = this.canvas, g = gameCanvas();
        if (!c) {
            c = this.canvas = this.surfaces === 2 && window.OffscreenCanvas ? new OffscreenCanvas(this.w, this.h) : document.createElement("canvas");
            c.width = this.w; c.height = this.h;
            this.ctx = c.getContext("2d", { alpha: false, desynchronized: this.surfaces === 2 });
        }
        var b = fit(g.width, g.height, this.w, this.h);
        if (b.w !== this.w || b.h !== this.h) { this.ctx.fillStyle = "#000"; this.ctx.fillRect(0, 0, this.w, this.h); }
        this.ctx.drawImage(g, b.x, b.y, b.w, b.h);
        return c;
    };

    // ---- the recorder --------------------------------------------------------------------------------------------------------------

    function Session(o, cb) {
        Base.call(this, o, cb);
        this.surfaces = 2;
        this.ring = []; this.ringBytes = 0; this.gotVideo = -1; this.gotSound = -1; this.saves = []; this.forgetTo = -1; this.keyNext = true; this.keyAt = -1; this.soundAt = -1; this.lastIn = 0; this.sinceKey = -1e12;
        this.line = new SoundLine();
        this.v = { codec: can.video, width: 0, height: 0, fps: o.fps, config: null, colour: [1, 1, 1, 0] };
        this.a = { codec: "", config: null, priming: 0, frame: 1024 };
        this.back = new Readback();
        var me = this;
        this.back.sink = function (d, w, h, pts) {
            me.encode(new VideoFrame(d, { format: "NV12", codedWidth: me.w, codedHeight: me.h, timestamp: pts, duration: Math.round(me.step), layout: [{ offset: 0, stride: me.w }, { offset: me.w * me.h, stride: me.w }],
                colorSpace: { primaries: "bt709", transfer: "bt709", matrix: "bt709", fullRange: false } }), pts);
        };
    }
    var S = Session.prototype = Object.create(Base.prototype);
    S.anchored = function (t) { this.line.anchor(t, Math.floor(this.clip0 * RATE / 1e6)); };
    S.pausing = function (on) { if (on) this.line.pause(); };
    S.open = function (choice) {
        var me = this, e, first = true;
        this.v.width = this.w; this.v.height = this.h;
        e = this.video = new VideoEncoder({
            output: function (chunk, meta) {
                if (e !== me.video || me.dead) return;
                var c = meta && meta.decoderConfig;
                if (c) {
                    if (c.description) me.v.config = new Uint8Array(c.description.buffer ? c.description.buffer.slice(c.description.byteOffset, c.description.byteOffset + c.description.byteLength) : c.description.slice(0));
                    if (c.colorSpace && c.colorSpace.matrix) me.v.colour = [PRIMARIES[c.colorSpace.primaries] || 1, TRANSFER[c.colorSpace.transfer] || 1, MATRIX[c.colorSpace.matrix] || 1, c.colorSpace.fullRange ? 128 : 0];
                }
                if (first) {
                    first = false;
                    me.hardware = choice === 1 || (choice === 0 && can.hardware);
                    me.name = "WebCodecs " + (me.v.codec === "h264" ? "H.264" : "VP9") + (me.hardware ? " (hardware)" : "");
                    if (!me.started) { me.started = true; if (me.cb) me.cb.tell({ type: STARTED, message: me.name, width: me.w, height: me.h }); }
                }
                var d = new Uint8Array(chunk.byteLength);
                chunk.copyTo(d);
                me.encodeUs = mean(me.encodeUs, Math.max(0, now() - (me.times[chunk.timestamp] || now())));
                delete me.times[chunk.timestamp];
                me.packet({ video: true, key: chunk.type === "key", pts: chunk.timestamp, data: d });
            },
            error: function (x) {
                if (e !== me.video || me.dead) return;
                // a browser that promises an encoder it doesn't have: its own software one takes over
                if (choice === 0 && me.encoded === 0) { try { me.open(2); me.keyNext = true; return; } catch (y) { x = y; } }
                me.fail(ENCODER_FAILED, (x && x.message) || String(x));
            }
        });
        this.times = {};
        e.configure(videoConfig(this.v.codec, { width: this.w, height: this.h, fps: this.fps, bitrate: this.bitrate }, choice));
    };
    S.startSound = function (pts) {
        var me = this, kind = can.sound;
        if (!this.o.sound) { this.soundMessage = "off"; return; }
        if (!connect || !kind) { this.soundMessage = "this browser can't compress sound"; return; }
        var a = this.a;
        a.codec = kind; a.frame = kind === "aac" ? 1024 : 960; a.priming = kind === "aac" ? AAC_PRIMING : 312;
        if (kind === "aac") learnPriming(function (n) { a.priming = n; });
        a.config = new Uint8Array([0x11, 0x90]);
        this.soundAt = this.soundNext = Math.floor(Math.floor(pts * RATE / 1e6) / a.frame) * a.frame;
        this.sound = new AudioEncoder({
            output: function (chunk, meta) {
                var c = meta && meta.decoderConfig && meta.decoderConfig.description, d = new Uint8Array(chunk.byteLength);
                if (c) { c = new Uint8Array(c.buffer ? c.buffer.slice(c.byteOffset, c.byteOffset + c.byteLength) : c.slice(0)); if (kind === "aac") a.config = c; else if (c.length >= 12) a.priming = c[10] | c[11] << 8; }
                chunk.copyTo(d);
                me.packet({ video: false, key: true, pts: me.soundNext, data: d });
                me.soundNext += a.frame;
            },
            error: function (x) { me.soundOn = false; me.sound = null; me.soundMessage = (x && x.message) || String(x); }
        });
        this.sound.configure(SOUNDS[kind]);
        this.soundOn = true;
        tap.sink = function (when, l, r, rate) { if (me.running()) me.line.write(when, l, r, rate); };
        this.sink = tap.sink;
        tapOn();
        if (!tap.ctx) this.soundMessage = "the game has played no sound yet";
    };
    S.soundUntil = function (sample) {
        var n = this.a.frame;
        while (this.sound && this.soundAt + n <= sample) {
            var d = new AudioData({ format: "f32-planar", sampleRate: RATE, numberOfFrames: n, numberOfChannels: 2, timestamp: Math.round(this.soundAt * 1e6 / RATE), data: this.line.read(this.soundAt, n) });
            this.sound.encode(d);
            d.close();
            this.soundAt += n;
        }
    };
    S.poll = function () { try { this.back.poll(); } catch (e) { this.fail(GRAPHICS_FAILED, e.message); } };
    S.add = function (before) {
        var t = now(), ok = false, why = "";
        if (this.rec && this.rec.from < 0 && !this.rec.ended) { this.rec.from = this.pts; this.keyNext = true; }
        if (this.keyNext) this.keyAt = this.pts;
        try {
            if (!this.video) { this.open(this.o.choice); this.startSound(this.pts); }
            if (this.video.encodeQueueSize <= 6) {
                if (this.screen) { this.encode(new VideoFrame(this.paint(), { timestamp: this.pts, duration: Math.round(this.step) }), this.pts); ok = true; }
                else if (!(ok = this.back.take(this.w / 4, this.h * 3 / 2, this.pts))) why = "there is no WebGL";
            }
        } catch (e) { why = (e && e.message) || String(e); if (this.video && this.video.state === "closed") return OK; }    // the encoder's own error tells the rest
        this.captureUs = mean(this.captureUs, before + now() - t);
        if (ok) { this.captured++; this.keyNext = false; return OK; }
        this.dropped++;
        if (this.rec && this.rec.from === this.pts) this.rec.from = -1;
        return why ? fail(GRAPHICS_FAILED, why) : OK;
    };
    S.encode = function (frame, pts) {
        if (!this.dead && this.video && this.video.state === "configured") {
            var key = pts === this.keyAt || pts - this.sinceKey >= 1e6 - this.step / 2;    // one every second of time, also when the game is slow
            if (key) this.sinceKey = pts;
            this.times[pts] = this.lastIn = now();
            this.video.encode(frame, { keyFrame: key });
            this.soundUntil(Math.floor(pts * RATE / 1e6) - RATE / 5);    // sound arrives a little later than the picture it belongs to
        }
        frame.close();
    };
    S.packet = function (p) {
        var a = this.a, r = this.rec;
        if (p.video) { this.encoded++; this.gotVideo = Math.max(this.gotVideo, p.pts); }
        else this.gotSound = Math.max(this.gotSound, (p.pts + a.frame - a.priming) * 1e6 / RATE);
        if (r && r.from >= 0) {
            var heard = p.pts - a.priming, inside = p.video ? p.pts >= r.from && (!r.ended || p.pts <= r.to)
                : heard + 2 * a.frame > r.from * RATE / 1e6 && (!r.ended || heard < (r.to + this.step) * RATE / 1e6);
            if (inside) {
                if (!r.file) r.file = new Mp4(this.v, a);
                r.file.add(p);
                if (r.cb && now() - r.told > 1000000) { r.told = now(); r.cb.tell({ type: PROGRESS, path: r.path, seconds: r.file.seconds(), bytes: r.file.at, frames: r.file.vs.length }); }
            }
        }
        if (this.o.buffer > 0 && (p.video ? p.pts : p.pts * 1e6 / RATE) > this.forgetTo) {
            this.ring.push(p);
            this.ringBytes += p.data.length;
            if (p.video) this.trim();
        }
        this.finish(false);
    };
    S.trim = function () {
        if (this.saves.length) return;    // a save still waits for its last sound: what it needs must stay
        var wish = this.gotVideo + this.step - this.o.buffer * 1e6, a = this.a, me = this;
        for (;;) {
            for (var keys = [], i = 0; i < this.ring.length && keys.length < 3; i++) if (this.ring[i].video && this.ring[i].key) keys.push(this.ring[i]);
            // the last whole second always stays: a low limit never leaves an empty buffer
            if (!(keys.length >= 2 && keys[1].pts <= wish) && !(keys.length >= 3 && this.ringBytes > this.o.maxMb * 1048576)) return;
            var second = keys[1].pts, from = second * RATE / 1e6 + a.priming - 2 * a.frame;
            this.ring = this.ring.filter(function (p) { var stay = p.video ? p.pts >= second : p.pts >= from; if (!stay) me.ringBytes -= p.data.length; return stay; });
        }
    };
    S.finish = function (all) {
        var me = this, a = this.a, t = now();
        this.saves = this.saves.filter(function (s) {
            if (!all && t < s.deadline && !(me.gotVideo >= s.end && (!me.soundOn || me.gotSound >= s.end))) return true;
            var end = Math.min(s.end, me.gotVideo), wish = end + me.step - (s.seconds > 0 ? s.seconds : me.o.buffer) * 1e6, from = -1, file = new Mp4(me.v, a);
            me.ring.forEach(function (p) { if (p.video && p.key && p.pts <= end && (from < 0 || p.pts <= wish)) from = p.pts; });
            if (from >= 0) me.ring.forEach(function (p) {
                var heard = p.pts - a.priming;
                if (p.video ? p.pts >= from && p.pts <= end : heard + 2 * a.frame > from * RATE / 1e6 && heard < (end + me.step) * RATE / 1e6) file.add(p);
            });
            me.store(s, file, "the buffer is empty");
            return false;
        });
        var r = this.rec;
        if (r && (r.ended || all) && (all || r.cancel || r.from < 0 || t >= r.deadline || (this.gotVideo >= r.to && (!this.soundOn || this.gotSound >= r.to)))) {
            this.rec = null;
            if (r.cancel) { if (r.cb) r.cb.end({ type: FAILED, error: CANCELLED, message: "cancelled", path: r.path }); }
            else this.store(r, r.file, "no picture was recorded");
        }
        if (!this.timer && !this.stopped && (this.saves.length || (this.rec && this.rec.ended))) this.timer = setTimeout(function () {
            me.timer = 0;
            if (me.dead || me.stopped) return;
            if (now() - me.lastIn > 200000) {    // paused, or the game stands still: the encoders give what they have
                me.poll();
                me.soundUntil(Math.floor((me.lastPts() + me.step) * RATE / 1e6) + a.priming + a.frame);
                if (me.video && me.video.state === "configured" && !me.flushing) { me.flushing = true; me.video.flush().then(function () { me.flushing = false; me.keyNext = true; }, function () { me.flushing = false; }); }
                if (me.sound && me.sound.encodeQueueSize === 0 && a.codec === "opus") me.sound.flush().catch(function () { });
            }
            me.finish(false);
        }, 50);
    };
    S.store = function (s, file, empty) {
        var e = { type: FAILED, path: s.path, error: NOTHING_RECORDED, message: empty };
        if (file && file.vs.length) {
            try {
                var blob = file.finish();
                keep(s.path, blob);
                e = { type: SAVED, path: s.path, progress: 1, seconds: file.seconds(), bytes: blob.size, frames: file.vs.length, width: this.w, height: this.h };
            } catch (x) { e = { type: FAILED, path: s.path, error: FILE_FAILED, message: x.message }; }
        }
        if (s.cb) s.cb.end(e);
    };
    S.save = function (path, seconds, cb) {
        if (this.o.buffer <= 0) return fail(NOTHING_RECORDED, "buffer_seconds is 0: nothing is kept");
        if (!this.captured) return fail(NOTHING_RECORDED, "no picture was captured yet: call gameplay_clip_capture every frame");
        this.saves.push({ path: path, seconds: seconds, cb: cb, end: this.lastPts(), deadline: now() + 2000000 });
        this.finish(false);
        return OK;
    };
    S.record = function (path, cb) {
        if (this.rec) return fail(ALREADY_RECORDING, "a recording is open already");
        this.rec = { path: path, cb: cb, from: -1, to: -1, told: 0, ended: false, cancel: false, file: null };
        return OK;
    };
    S.recordEnd = function (cancel) {
        var r = this.rec;
        if (!r || r.ended) return fail(NOT_RECORDING, "no recording is open");
        r.ended = true; r.cancel = cancel; r.to = this.lastPts(); r.deadline = now() + 2000000;
        this.finish(false);
        return OK;
    };
    S.clear = function () { this.forgetTo = this.lastPts(); this.keyNext = true; this.ring = []; this.ringBytes = 0; };
    S.stop = function () {
        var me = this, jobs = [];
        if (this.stopped) return;
        this.poll();
        this.stopped = true;
        clearTimeout(this.timer);
        try {
            if (this.sound) { this.soundUntil(Math.floor((this.lastPts() + this.step) * RATE / 1e6) + this.a.priming + this.a.frame); jobs.push(this.sound.flush()); }
            if (this.video && this.video.state === "configured") jobs.push(this.video.flush());
        } catch (e) { }
        Promise.all(jobs.map(function (j) { return j.catch(function () { }); })).then(function () {
            if (me.dead) return;
            me.finish(true);
            if (me.cb) me.cb.end({ type: STOPPED });
            me.free();
        });
    };
    S.fail = function (error, why) {
        if (this.dead) return;
        this.saves.concat(this.rec || []).forEach(function (s) { if (s.cb) s.cb.end({ type: FAILED, error: error, message: why, path: s.path }); });
        this.saves = []; this.rec = null;
        if (this.cb) this.cb.end({ type: FAILED, error: error, message: why });
        this.free();
    };
    S.free = function () {
        this.dead = true;
        if (tap.sink === this.sink) { tap.sink = null; tapFree(); }
        [this.video, this.sound].forEach(function (e) { try { if (e && e.state !== "closed") e.close(); } catch (x) { } });
        if (this.back.gl) this.back.free();
        this.ring = []; this.ringBytes = 0; this.canvas = null;
    };
    S.buffered = function () { var k = this.ring.find(function (p) { return p.video && p.key; }); return k ? (this.gotVideo - k.pts + this.step) / 1e6 : 0; };
    S.memory = function () { return this.ringBytes + this.back.memory() + (this.canvas ? this.w * this.h * 4 : 0) + (this.soundOn ? RATE * 32 : 0); };
    S.recorded = function () { var r = this.rec; return r && r.file ? [r.file.seconds(), r.file.at] : [0, 0]; };

    // ... and how much it really is: a beep goes through the encoder and the decoder, once in a page's life
    var learnt = null;
    function learnPriming(tell) {
        if (!learnt) learnt = new Promise(function (done) {
            var FROM = 4096, N = 1024, dec = null, heard = [], enc = new AudioEncoder({
                output: function (chunk, meta) {
                    if (!dec) {
                        dec = new AudioDecoder({ output: function (d) { var x = new Float32Array(d.numberOfFrames); d.copyTo(x, { planeIndex: 0, format: "f32-planar" }); heard.push(x); d.close(); }, error: function () { done(0); } });
                        dec.configure({ codec: "mp4a.40.2", sampleRate: RATE, numberOfChannels: 2, description: (meta && meta.decoderConfig && meta.decoderConfig.description) || new Uint8Array([0x11, 0x90]) });
                    }
                    dec.decode(chunk);
                },
                error: function () { done(0); }
            });
            enc.configure(SOUNDS.aac);
            for (var i = 0; i < 12; i++) {
                var x = new Float32Array(N * 2);
                for (var k = 0; k < N; k++) if (i * N + k >= FROM) x[k] = x[N + k] = 0.6 * Math.sin((i * N + k - FROM) * 2 * Math.PI * 1000 / RATE);
                var d = new AudioData({ format: "f32-planar", sampleRate: RATE, numberOfFrames: N, numberOfChannels: 2, timestamp: Math.round(i * N * 1e6 / RATE), data: x });
                enc.encode(d); d.close();
            }
            enc.flush().then(function () { return dec.flush(); }).then(function () {
                var at = 0;
                for (var j = 0; j < heard.length; j++) for (var k = 0; k < heard[j].length; k++, at++) if (Math.abs(heard[j][k]) > 0.4) { done(at - FROM - 6); j = heard.length; break; }    // a sine of 0.6 needs 6 samples to get there
                enc.close(); dec.close(); done(0);
            }).catch(function () { done(0); });
        }).then(function (n) { return n > -64 && n < 4097 ? Math.max(0, n) : AAC_PRIMING; }, function () { return AAC_PRIMING; });
        learnt.then(tell);
    }
    var AAC_PRIMING = /Mac|iPhone|iPad/.test(navigator.platform) ? 2112 : 1024;    // silence that the system's AAC encoder puts in front

    // ---- browsers without WebCodecs ------------------------------------------------------------------------------------------------
    // MediaRecorder gives whole files only. Two of them run, each started buffer_seconds after the other: the older one always reaches back
    // far enough. So a clip can be up to twice as long as asked for, and the next one right after it shorter.

    function Simple(o, cb) { Base.call(this, o, cb); this.surfaces = 1; this.tapes = []; this.stream = null; }
    var M = Simple.prototype = Object.create(Base.prototype);
    M.anchored = M.poll = M.finish = function () { };
    M.pausing = function (on) { this.all().forEach(function (t) { try { if (on) t.r.pause(); else t.r.resume(); } catch (e) { } t.mark(on); }); };
    M.all = function () { return this.tapes.concat(this.rec ? [this.rec.tape] : []); };
    M.tape = function () {
        var t = { parts: [], size: 0, time: 0, since: this.paused ? 0 : now(), frames: this.captured, r: new MediaRecorder(this.stream, { mimeType: can.simple, videoBitsPerSecond: this.bitrate, audioBitsPerSecond: 128000 }) }, me = this;
        t.mark = function (on) { if (t.since) t.time += now() - t.since; t.since = on ? 0 : now(); };
        t.age = function () { return (t.time + (t.since ? now() - t.since : 0)) / 1e6; };
        t.r.ondataavailable = function (e) { if (e.data.size) { t.parts.push(e.data); t.size += e.data.size; } };
        t.r.onerror = function (e) { me.fail(ENCODER_FAILED, (e.error && e.error.message) || "MediaRecorder failed"); };
        t.r.start(1000);
        if (this.paused) t.r.pause();
        return t;
    };
    M.add = function (before) {
        var t = now(), me = this;
        try {
            if (this.screen) this.paint();
            else {
                // a surface, as it is: its first row is the top
                var gl = glOf(), d = new Uint8ClampedArray(this.sw * this.sh * 4), src = this.src || (this.src = document.createElement("canvas"));
                gl.readPixels(0, 0, this.sw, this.sh, gl.RGBA, gl.UNSIGNED_BYTE, new Uint8Array(d.buffer));
                for (var i = 3; i < d.length; i += 4) d[i] = 255;
                if (src.width !== this.sw || src.height !== this.sh) { src.width = this.sw; src.height = this.sh; }
                src.getContext("2d").putImageData(new ImageData(d, this.sw, this.sh), 0, 0);
                if (!this.canvas) { this.canvas = document.createElement("canvas"); this.canvas.width = this.w; this.canvas.height = this.h; this.ctx = this.canvas.getContext("2d", { alpha: false }); }
                var b = fit(this.sw, this.sh, this.w, this.h);
                this.ctx.drawImage(src, b.x, b.y, b.w, b.h);
            }
            if (!this.stream) {
                this.stream = this.canvas.captureStream(this.fps);
                if (this.o.sound && tap.ctx) {
                    this.out = tap.ctx.createMediaStreamDestination();
                    connect.call(tap.bus, this.out);
                    // the recorder gets nothing at all while nothing plays, and what comes later would move forward: so there is always something, far too quiet to hear
                    this.hum = tap.ctx.createConstantSource();
                    this.hum.offset.value = 0.00002;
                    connect.call(this.hum, this.out);
                    this.hum.start();
                    this.stream.addTrack(this.out.stream.getAudioTracks()[0]);
                    this.soundOn = true;
                } else this.soundMessage = this.o.sound ? "the game has played no sound yet" : "off";
                this.name = "MediaRecorder " + can.simple;
                if (this.o.buffer > 0) this.tapes.push(this.tape());
                this.started = true;
                if (this.cb) this.cb.tell({ type: STARTED, message: this.name, width: this.w, height: this.h });
            }
            if (this.rec && !this.rec.tape) this.rec.tape = this.tape();
        } catch (e) { this.fail(ENCODER_FAILED, e.message); return OK; }
        this.captured++; this.encoded++;
        if (this.o.buffer > 0 && this.tapes.length && this.tapes[this.tapes.length - 1].age() >= this.o.buffer) {
            this.tapes.push(this.tape());
            while (this.tapes.length > 2) this.drop(this.tapes.shift());
        }
        if (this.rec && this.rec.cb && now() - this.rec.told > 1000000) { var r = this.rec; r.told = now(); r.cb.tell({ type: PROGRESS, path: r.path, seconds: r.tape.age(), bytes: r.tape.size }); }
        this.captureUs = mean(this.captureUs, before + now() - t);
        return OK;
    };
    M.drop = function (t) { t.r.ondataavailable = null; try { t.r.stop(); } catch (e) { } };
    M.take = function (t, s) {    // ends a tape; its file is the answer
        var me = this, seconds = t.age(), frames = this.captured - t.frames;
        this.open = (this.open || 0) + 1;
        t.r.onstop = function () {
            var blob = new Blob(t.parts, { type: can.simple.split(";")[0] });
            if (blob.size) keep(s.path, blob);
            if (s.cb) s.cb.end(blob.size ? { type: SAVED, path: s.path, progress: 1, seconds: seconds, bytes: blob.size, frames: frames, width: me.w, height: me.h } : { type: FAILED, path: s.path, error: NOTHING_RECORDED, message: "no picture was recorded" });
            if (--me.open === 0 && me.ending) me.ending();
        };
        t.r.stop();
    };
    M.save = function (path, seconds, cb) {
        if (this.o.buffer <= 0) return fail(NOTHING_RECORDED, "buffer_seconds is 0: nothing is kept");
        if (!this.captured || !this.tapes.length) return fail(NOTHING_RECORDED, "no picture was captured yet: call gameplay_clip_capture every frame");
        var i = this.tapes.length - 1;
        while (i > 0 && (seconds <= 0 || this.tapes[i].age() < seconds)) i--;
        this.take(this.tapes.splice(i, 1)[0], { path: path, cb: cb });
        if (!this.stopped) this.tapes.push(this.tape());
        return OK;
    };
    M.record = function (path, cb) {
        if (this.rec) return fail(ALREADY_RECORDING, "a recording is open already");
        this.rec = { path: path, cb: cb, told: now(), tape: null };
        return OK;
    };
    M.recordEnd = function (cancel) {
        var r = this.rec;
        if (!r) return fail(NOT_RECORDING, "no recording is open");
        this.rec = null;
        if (r.tape && !cancel) { this.take(r.tape, r); return OK; }
        if (r.tape) this.drop(r.tape);
        if (r.cb) r.cb.end({ type: FAILED, error: cancel ? CANCELLED : NOTHING_RECORDED, message: cancel ? "cancelled" : "no picture was recorded", path: r.path });
        return OK;
    };
    M.clear = function () { var me = this; this.tapes.forEach(function (t) { me.drop(t); }); this.tapes = this.stream && this.o.buffer > 0 ? [this.tape()] : []; };
    M.stop = function () {
        var me = this;
        if (this.stopped) return;
        if (this.rec) this.recordEnd(false);
        this.stopped = true;
        this.ending = function () { if (me.cb) me.cb.end({ type: STOPPED }); me.free(); };
        if (!this.open) this.ending();
    };
    M.fail = function (error, why) {
        if (this.dead) return;
        if (this.rec && this.rec.cb) this.rec.cb.end({ type: FAILED, error: error, message: why, path: this.rec.path });
        this.rec = null;
        if (this.cb) this.cb.end({ type: FAILED, error: error, message: why });
        this.free();
    };
    M.free = function () {
        var me = this;
        this.dead = true;
        this.tapes.forEach(function (t) { me.drop(t); });
        this.tapes = [];
        if (this.out) try { disconnect.call(tap.bus, this.out); } catch (e) { }
        if (this.hum) try { this.hum.stop(); disconnect.call(this.hum); } catch (e) { }
        this.out = this.hum = null;
        if (this.stream) this.stream.getTracks().forEach(function (t) { t.stop(); });
    };
    M.buffered = function () { return this.tapes.length && this.captured > this.tapes[0].frames ? Math.min(this.tapes[0].age(), this.o.buffer) : 0; };
    M.memory = function () { return this.all().reduce(function (n, t) { return n + (t ? t.size : 0); }, 0) + this.w * this.h * 8; };
    M.recorded = function () { var t = this.rec && this.rec.tape; return t ? [t.age(), t.size] : [0, 0]; };

    // ---- the functions ----------------------------------------------------------------------------------------------------------------

    var session = null, lastError = "", sharing = false, api = {};
    function fail(code, why) { lastError = why; return code; }
    function running() { if (session && session.running()) return session; fail(NOT_RUNNING, "the recorder is off: call gameplay_clip_start"); return null; }
    function badPath(p) { return !p || p.length > 1000 || /[\/\\]$|\0/.test(p); }
    function refuse(code, why, cb) { if (cb) queue.push(release(cb)); return why ? fail(code, why) : code; }
    function release(cb) { var w = new Writer(); w.raw(cb.handle); w.u8(2); return w.bytes; }

    api.GMGameplayClips_invocation_handler = function (ab, size) {    // an array of packets: as many as fit
        var u8 = new Uint8Array(ab), room = Math.min(size, u8.length), n = 0, at = 3;
        if (!queue.length) return 0;
        if (3 + queue[0].length > room) return -3 - queue[0].length;
        while (n < queue.length && n < 65535 && at + queue[n].length <= room) { u8.set(queue[n], at); at += queue[n++].length; }
        u8[0] = TAG_ARRAY; u8[1] = n & 255; u8[2] = n >> 8;
        queue.splice(0, n);
        return at;
    };
    api.gameplay_clip_get_version = function () { return VERSION; };
    api.gameplay_clip_last_error = function () { return lastError; };
    api.gameplay_clip_is_supported = function () { return supported() ? 1 : 0; };
    api.gameplay_clip_get_support = function (ab, size) {
        var ok = supported(), s = simple(), type = can.simple, sound = ok && !!connect && (s ? true : !!can.sound), test = null;
        try { test = new File([new Uint8Array(1)], "clip.mp4", { type: "video/mp4" }); } catch (e) { }
        return writeTo(ab, size, function (w) {
            w.bool(ok); w.str(ok ? "" : "this browser can't record video");
            w.str(!ok ? "" : s ? (/mp4/.test(type) ? "h264" : /vp9/.test(type) ? "vp9" : "vp8") : can.video);
            w.str(!sound ? "" : s ? (/mp4/.test(type) ? "aac" : "opus") : can.sound);
            w.bool(sound); w.str(sound ? "" : "this browser can't compress sound");
            w.bool(!!(test && navigator.canShare && navigator.canShare({ files: [test] }))); w.bool(true);
        });
    };
    api.gameplay_clip_shutdown = function () { if (session) session.stop(); session = null; return OK; };
    api.gameplay_clip_start = function (ab) {
        var r = new Reader(ab), o = { width: 0, height: 0, fps: 30, buffer: 15, maxMb: 64, quality: 1, bitrate: 0, sound: 1, choice: 0 };
        if (r.bool()) {
            o.width = r.opt(R.i32, 0); o.height = r.opt(R.i32, 0); o.fps = r.opt(R.i32, 30); o.buffer = r.opt(R.f64, 15); o.maxMb = r.opt(R.i32, 64);
            o.quality = r.opt(R.i32, 1); o.bitrate = r.opt(R.i32, 0); o.sound = r.opt(R.i32, 1); o.choice = r.opt(R.i32, 0);
        }
        var cb = r.fn(), no = function (why) { return refuse(INVALID_ARGUMENT, why, cb); };
        if (session && session.running()) return refuse(ALREADY_RUNNING, "the recorder is on already: call gameplay_clip_stop first", cb);
        if (!supported()) return refuse(NOT_SUPPORTED, "this browser can't record video", cb);
        if (o.sound < 0 || o.sound > 1) return no("sound must be a GameplayClipSound");
        if ((o.width === 0) !== (o.height === 0)) return no("set width and height, or none of them");
        if (o.width && (o.width < 64 || o.width > 3840 || o.height < 64 || o.height > 3840)) return no("width and height must be 64 to 3840");
        if (o.fps < 5 || o.fps > 60) return no("frame_rate must be 5 to 60");
        if (!(o.buffer >= 0 && o.buffer <= 120)) return no("buffer_seconds must be 0 to 120");
        if (o.maxMb < 1 || o.maxMb > 1024) return no("buffer_max_megabytes must be 1 to 1024");
        if (o.quality < 0 || o.quality > 2) return no("quality must be a GameplayClipQuality");
        if (o.bitrate && (o.bitrate < 100000 || o.bitrate > 100000000)) return no("bitrate must be 100000 to 100000000");
        if (o.choice < 0 || o.choice > 2) return no("encoder must be a GameplayClipEncoder");
        o.width = Math.floor((o.width + 8) / 16) * 16; o.height = Math.floor((o.height + 8) / 16) * 16;
        session = simple() ? new Simple(o, cb) : new Session(o, cb);
        session.born = now();
        return OK;
    };
    api.gameplay_clip_stop = function () { var s = running(); if (!s) return NOT_RUNNING; s.stop(); session = null; return OK; };
    api.gameplay_clip_save_last = function (ab) {
        var r = new Reader(ab), path = r.str(), seconds = r.f64(), cb = r.fn(), s;
        if (badPath(path)) return refuse(INVALID_ARGUMENT, "the path must be a file name, such as \"best.mp4\"", cb);
        if (!(seconds >= 0 && seconds <= 100000)) return refuse(INVALID_ARGUMENT, "seconds must be 0 or more", cb);
        if (!(s = running())) return refuse(NOT_RUNNING, "", cb);
        var code = s.save(path, seconds, cb);
        return code === OK ? OK : refuse(code, "", cb);
    };
    api.gameplay_clip_record_start = function (ab) {
        var r = new Reader(ab), path = r.str(), cb = r.fn(), s;
        if (badPath(path)) return refuse(INVALID_ARGUMENT, "the path must be a file name, such as \"best.mp4\"", cb);
        if (!(s = running())) return refuse(NOT_RUNNING, "", cb);
        var code = s.record(path, cb);
        return code === OK ? OK : refuse(code, "", cb);
    };
    api.gameplay_clip_record_stop = function () { var s = running(); return s ? s.recordEnd(false) : NOT_RUNNING; };
    api.gameplay_clip_record_cancel = function () { var s = running(); return s ? s.recordEnd(true) : NOT_RUNNING; };
    api.gameplay_clip_set_paused = function (on) { var s = running(); if (!s) return NOT_RUNNING; s.pause(!!on); return OK; };
    api.gameplay_clip_clear_buffer = function () { var s = running(); if (!s) return NOT_RUNNING; s.clear(); return OK; };
    api.gameplay_clip_is_running = function () { return session && session.running() ? 1 : 0; };
    api.gameplay_clip_is_recording = function () { var r = session && session.running() && session.rec; return r && !r.ended ? 1 : 0; };
    api.gameplay_clip_get_stats = function (ab, size) {
        var s = session && session.running() ? session : new Base({ width: 0, height: 0, fps: 0, bitrate: 0 }, null), on = s === session, r = on ? s.recorded() : [0, 0];
        return writeTo(ab, size, function (w) {
            w.bool(on); w.bool(on && s.rec && !s.rec.ended); w.bool(s.paused); w.i32(s.w); w.i32(s.h); w.i32(s.fps); w.i32(s.bitrate);
            w.str(s.name); w.bool(s.hardware); w.str(!s.name ? "" : s.surfaces === 1 ? (/mp4/.test(can.simple) ? "h264" : /vp9/.test(can.simple) ? "vp9" : "vp8") : can.video);
            w.bool(s.soundOn); w.str(s.soundMessage); w.f64(on ? s.buffered() : 0); w.f64(on ? s.ringBytes || 0 : 0); w.f64(on ? s.memory() : 0);
            w.i32(s.captured); w.i32(s.encoded); w.i32(s.dropped); w.f64(s.captureUs / 1000); w.f64(s.encodeUs / 1000); w.f64(r[0]); w.f64(r[1]);
        });
    };
    function nameFor(path) {    // MediaRecorder may have made a WebM file: then the name says so
        var n = path.replace(/^.*[\/\\]/, "");
        return /webm/.test(files[path].blob.type) ? n.replace(/\.mp4$/i, "") + ".webm" : n;
    }
    api.gameplay_clip_share = function (ab) {
        var r = new Reader(ab), path = r.str(), text = r.str(), cb = r.fn(), f = files[path], file;
        if (!f) return refuse(FILE_NOT_FOUND, "there is no clip " + path, cb);
        if (sharing) return refuse(BUSY, "the share menu is already open", cb);
        function end(type, error, message) { sharing = false; if (cb) cb.end({ type: type, error: error, message: message, path: path }); }
        file = new File([f.blob], nameFor(path), { type: f.blob.type });
        var what = { files: [file] };
        if (text) what.text = text;
        sharing = true;
        if (!navigator.canShare || !navigator.canShare(what)) { end(FAILED, NOT_SUPPORTED, "this browser has no share menu for videos: use gameplay_clip_download"); return OK; }
        navigator.share(what).then(function () { end(SHARED, OK, ""); }, function (e) {
            if (e && e.name === "AbortError") end(FAILED, CANCELLED, "the player closed the share menu");
            else end(FAILED, NOT_SUPPORTED, (e && e.message) || String(e));
        });
        return OK;
    };
    api.gameplay_clip_download = function (path) {
        if (!files[path]) return fail(FILE_NOT_FOUND, "there is no clip " + path);
        var a = document.createElement("a");
        a.href = urlOf(path); a.download = nameFor(path); a.style.display = "none";
        document.body.appendChild(a);
        a.click();
        a.remove();
        return OK;
    };
    api.gameplay_clip_get_url = function (path) { letVideosIn(); return urlOf(path); };
    api.gameplay_clip_delete = function (path) { if (!files[path]) return fail(FILE_NOT_FOUND, "there is no clip " + path); forget(path); return OK; };

    api.gameplay_clip_core_set_folder = function () { return OK; };
    api.gameplay_clip_core_set_graphics = function () { return OK; };
    // The browser says only after a moment what it can compress. Until then there are no pictures, at most 3 seconds
    function answered() {
        var s = session, r;
        if (!s || s.last >= 0) return true;
        if (!can.ready && now() - s.born < 3000000) return false;
        if (s instanceof Session && simple() && can.simple) {
            session = new Simple(s.o, s.cb);
            session.paused = s.paused;
            if ((r = s.rec)) session.record(r.path, r.cb);
        }
        return true;
    }
    api.gameplay_clip_core_frame_due = function (w, h, screen) { if (!session || !answered()) return 0; session.poll(); return session && !session.dead ? session.due(w, h, screen > 0.5) : 0; };
    api.gameplay_clip_core_frame_size = function () { return session ? session.w * 65536 + session.h : 0; };
    api.gameplay_clip_core_copy_screen = function () { return fail(NOT_SUPPORTED, "not needed here"); };
    api.gameplay_clip_core_frame_swapped = function () { return 0; };
    api.gameplay_clip_core_frame_add = function (us) { return session ? session.add(us) : OK; };

    Object.keys(api).forEach(function (k) { window["__EXT_NATIVE__" + k] = api[k]; });
})();
