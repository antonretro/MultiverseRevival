// spcrender.cpp - small SPC700 + S-DSP emulator that renders a .spc file to a WAV (32 kHz stereo 16-bit)
// and logs every voice key-on (for loop detection).
// Written for the Multiverse Revival music rip. Modelled on the documented hardware behaviour
// (blargg's snes_spc / SPC_DSP design: BRR decode, gaussian interpolation, ADSR/GAIN with the
// shared rate counter, noise, pitch modulation, 8-tap FIR echo, timers), but processed per sample.
//
// Build: g++ -O2 -std=c++20 -o spcrender.exe spcrender.cpp
// Usage: spcrender in.spc out.wav seconds [events.txt]
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <cmath>
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#include <vector>
#include <string>

typedef uint8_t u8; typedef int8_t s8; typedef uint16_t u16; typedef int16_t s16; typedef uint32_t u32;

static inline int clamp16(int v) { return v < -32768 ? -32768 : (v > 32767 ? 32767 : v); }

static const u8 IPL_ROM[64] = {
  0xCD,0xEF,0xBD,0xE8,0x00,0xC6,0x1D,0xD0,0xFC,0x8F,0xAA,0xF4,0x8F,0xBB,0xF5,0x78,
  0xCC,0xF4,0xD0,0xFB,0x2F,0x19,0xEB,0xF4,0xD0,0xFC,0x7E,0xF4,0xD0,0x0B,0xE4,0xF5,
  0xCB,0xF4,0xD7,0x00,0xFC,0xD0,0xF3,0xAB,0x01,0x10,0xEF,0x7E,0xF4,0x10,0xEB,0xBA,
  0xF6,0xDA,0x00,0xBA,0xF4,0xC4,0xF4,0xDD,0x5D,0xD0,0xDB,0x1F,0x00,0x00,0xC0,0xFF };

// ---------------------------------------------------------------- DSP
static short gauss[512];
static void build_gauss() {
  // Gaussian-shaped 4-tap kernel, normalised so every phase sums to 2048 (hardware sums ~2048-2049).
  double t[512];
  for (int n = 0; n < 512; n++) {
    double k = 0.5 + n;
    double s = std::sin(M_PI * k * 1.280 / 1024);
    double c1 = (std::cos(M_PI * k * 2.000 / 1023) - 1) * 0.50;
    double c2 = (std::cos(M_PI * k * 4.000 / 1023) - 1) * 0.08;
    double r = s * (c1 + c2 + 1.0) / k;
    t[511 - n] = r;
  }
  for (int ph = 0; ph < 256; ph++) {
    double sum = t[ph] + t[ph + 256] + t[511 - ph] + t[255 - ph];
    double sc = 2048.0 / sum;
    int a = (int)std::lround(t[ph] * sc), b = (int)std::lround(t[ph + 256] * sc);
    int c = (int)std::lround(t[511 - ph] * sc), d = (int)std::lround(t[255 - ph] * sc);
    gauss[ph] = a; gauss[ph + 256] = b; gauss[511 - ph] = c; gauss[255 - ph] = d;
  }
}

static const int SIMPLE_COUNTER_RANGE = 2048 * 5 * 3;
static const u16 counter_rates[32] = {
  SIMPLE_COUNTER_RANGE + 1, 2048, 1536, 1280, 1024, 768, 640, 512, 384, 320, 256, 192, 160, 128, 96,
  80, 64, 48, 40, 32, 24, 20, 16, 12, 10, 8, 6, 5, 4, 3, 2, 1 };
static const u16 counter_offsets[32] = {
  1, 0, 1040, 536, 0, 1040, 536, 0, 1040, 536, 0, 1040, 536, 0, 1040, 536, 0, 1040,
  536, 0, 1040, 536, 0, 1040, 536, 0, 1040, 536, 0, 1040, 0, 0 };

enum { ENV_RELEASE, ENV_ATTACK, ENV_DECAY, ENV_SUSTAIN };

struct Voice {
  int buf[12 * 2];   // decoded samples, duplicated so a 4-sample window never wraps
  int buf_pos = 0;
  int interp_pos = 0;
  int brr_addr = 0;
  int brr_offset = 1;
  int kon_delay = 0;
  int env_mode = ENV_RELEASE;
  int env = 0;
  int hidden_env = 0;
  int out = 0;
};

struct Dsp {
  u8 regs[128];
  u8 *ram;
  Voice v[8];
  int counter = 0;
  int every_other = 1;
  int kon = 0, new_kon = 0, koff = 0;
  int noise = 0x4000;
  int endx = 0;
  int echo_offset = 0, echo_length = 0;
  int echo_hist[8][2];
  int echo_hist_pos = 0;
  // event log
  FILE *ev = nullptr;
  long long sample_index = 0;

  void init(u8 *r, const u8 *initregs) {
    ram = r;
    memcpy(regs, initregs, 128);
    memset(echo_hist, 0, sizeof echo_hist);
    for (auto &vo : v) { memset(vo.buf, 0, sizeof vo.buf); }
    endx = regs[0x7C];
    new_kon = regs[0x4C];   // the dumper stores the key-on that was being written at dump time
    counter = 0;
  }
  bool read_counter(int rate) {
    return ((unsigned)counter + counter_offsets[rate]) % counter_rates[rate] == 0;
  }
  u8 read(int addr) {
    addr &= 0x7F;
    int vn = addr >> 4;
    switch (addr & 0x0F) {
      case 8: return (u8)(v[vn].env >> 4);
      case 9: return (u8)(v[vn].out >> 8);
    }
    if (addr == 0x7C) return (u8)endx;
    return regs[addr];
  }
  void write(int addr, int data) {
    if (addr & 0x80) return;
    regs[addr] = (u8)data;
    if (addr == 0x4C) new_kon = data;
    else if (addr == 0x7C) { endx = 0; regs[0x7C] = 0; }
  }

  void decode_brr(Voice &vo, int header) {
    int nyb = (ram[(vo.brr_addr + vo.brr_offset) & 0xFFFF] << 8) | ram[(vo.brr_addr + vo.brr_offset + 1) & 0xFFFF];
    int shift = header >> 4;
    int filter = header & 0x0C;
    int pos = vo.buf_pos;
    for (int i = 0; i < 4; i++, nyb <<= 4) {
      int s = (s16)nyb >> 12;
      s = (s << shift) >> 1;
      if (shift >= 0xD) s = (s >> 25) << 11;
      int p1 = vo.buf[(pos + 11) % 12];          // previous sample
      int p2 = vo.buf[(pos + 10) % 12] >> 1;     // one before
      if (filter >= 8) {
        s += p1; s -= p2;
        if (filter == 8) { s += p2 >> 4; s += (p1 * -3) >> 6; }
        else { s += (p1 * -13) >> 7; s += (p2 * 3) >> 4; }
      } else if (filter) {
        s += p1 >> 1; s += (-p1) >> 5;
      }
      s = clamp16(s);
      s = (s16)(s * 2);
      vo.buf[pos] = s; vo.buf[pos + 12] = s;
      pos = (pos + 1) % 12;
    }
    vo.buf_pos = pos;
  }

  int interpolate(const Voice &vo) {
    int off = (vo.interp_pos >> 4) & 0xFF;
    const short *fwd = gauss + 255 - off;
    const short *rev = gauss + off;
    const int *in = &vo.buf[(vo.interp_pos >> 12) + vo.buf_pos];
    int out;
    out  = (fwd[0]   * in[0]) >> 11;
    out += (fwd[256] * in[1]) >> 11;
    out += (rev[256] * in[2]) >> 11;
    out = (s16)out;
    out += (rev[0]   * in[3]) >> 11;
    out = clamp16(out);
    out &= ~1;
    return out;
  }

  void run_envelope(Voice &vo, int vbase) {
    int env = vo.env;
    if (vo.env_mode == ENV_RELEASE) {
      if ((env -= 0x8) < 0) env = 0;
      vo.env = env;
      return;
    }
    int rate;
    int adsr0 = regs[vbase + 5];
    int env_data = regs[vbase + 6];
    if (adsr0 & 0x80) {
      if (vo.env_mode >= ENV_DECAY) {
        env--; env -= env >> 8;
        rate = env_data & 0x1F;
        if (vo.env_mode == ENV_DECAY) rate = ((adsr0 >> 3) & 0x0E) + 0x10;
      } else {
        rate = (adsr0 & 0x0F) * 2 + 1;
        env += rate < 31 ? 0x20 : 0x400;
      }
    } else {
      env_data = regs[vbase + 7];
      int mode = env_data >> 5;
      if (mode < 4) { env = env_data * 0x10; rate = 31; }
      else {
        rate = env_data & 0x1F;
        if (mode == 4) env -= 0x20;
        else if (mode < 6) { env--; env -= env >> 8; }
        else {
          env += 0x20;
          if (mode > 6 && (unsigned)vo.hidden_env >= 0x600) env += 0x8 - 0x20;
        }
      }
    }
    if ((env >> 8) == (env_data >> 5) && vo.env_mode == ENV_DECAY) vo.env_mode = ENV_SUSTAIN;
    vo.hidden_env = env;
    if ((unsigned)env > 0x7FF) {
      env = (env < 0 ? 0 : 0x7FF);
      if (vo.env_mode == ENV_ATTACK) vo.env_mode = ENV_DECAY;
    }
    if (read_counter(rate)) vo.env = env;
  }

  void sample(s16 *outLR) {
    // every other sample: latch KON / KOFF
    every_other ^= 1;
    if (every_other) new_kon &= ~kon;
    if (every_other) { kon = new_kon; koff = regs[0x5C]; }
    if (--counter < 0) counter = SIMPLE_COUNTER_RANGE - 1;
    if (!read_counter(regs[0x6C] & 0x1F)) {
      // (counter not fired) nothing
    } else {
      int fb = (noise << 13) ^ (noise << 14);
      noise = (fb & 0x4000) ^ (noise >> 1);
    }
    int flg = regs[0x6C];
    int pmon = regs[0x2D], non = regs[0x3D], eon = regs[0x4D];
    int dir = regs[0x5D] * 0x100;
    int mainL = 0, mainR = 0, echoL = 0, echoR = 0;
    int prev_out = 0;
    int new_endx = endx;
    for (int i = 0; i < 8; i++) {
      Voice &vo = v[i];
      int vb = i << 4;
      int vbit = 1 << i;
      int pitch = (regs[vb + 2] | (regs[vb + 3] << 8)) & 0x3FFF;
      if ((pmon & vbit) && i > 0) pitch += ((prev_out >> 5) * pitch) >> 10;
      int srcn = regs[vb + 4];
      int entry = (dir + srcn * 4) & 0xFFFF;
      int brr_header = ram[vo.brr_addr & 0xFFFF];
      if (vo.kon_delay) {
        if (vo.kon_delay == 5) {
          vo.brr_addr = ram[entry] | (ram[(entry + 1) & 0xFFFF] << 8);
          vo.brr_offset = 1;
          vo.buf_pos = 0;
          brr_header = 0;
          new_endx &= ~vbit;
        }
        vo.env = 0; vo.hidden_env = 0;
        vo.interp_pos = 0;
        if (--vo.kon_delay & 3) vo.interp_pos = 0x4000;
        pitch = 0;
      }
      int output = interpolate(vo);
      if (non & vbit) output = (s16)(noise * 2);
      vo.out = ((output * vo.env) >> 11) & ~1;
      prev_out = vo.out;
      if ((flg & 0x80) || (brr_header & 3) == 1) { vo.env_mode = ENV_RELEASE; vo.env = 0; }
      if (every_other) {
        if (koff & vbit) vo.env_mode = ENV_RELEASE;
        if (kon & vbit) {
          vo.kon_delay = 5; vo.env_mode = ENV_ATTACK;
          if (ev) fprintf(ev, "%lld %d %02X %02X%02X %02X %02X %02X%02X%02X %02X%02X%02X%02X\n", sample_index, i, srcn,
                          regs[vb + 3], regs[vb + 2], regs[vb + 0], regs[vb + 1], regs[vb + 5], regs[vb + 6], regs[vb + 7],
                          regs[0x0C], regs[0x1C], regs[0x2C], regs[0x3C]);
        }
      }
      if (!vo.kon_delay) run_envelope(vo, vb);
      // BRR decode
      if (vo.interp_pos >= 0x4000) {
        int hdr = ram[vo.brr_addr & 0xFFFF];
        decode_brr(vo, hdr);
        if ((vo.brr_offset += 2) >= 9) {
          vo.brr_addr = (vo.brr_addr + 9) & 0xFFFF;
          if (hdr & 1) {
            vo.brr_addr = ram[(entry + 2) & 0xFFFF] | (ram[(entry + 3) & 0xFFFF] << 8);
            new_endx |= vbit;
          }
          vo.brr_offset = 1;
        }
      }
      vo.interp_pos = (vo.interp_pos & 0x3FFF) + pitch;
      if (vo.interp_pos > 0x7FFF) vo.interp_pos = 0x7FFF;
      int l = (vo.out * (s8)regs[vb + 0]) >> 7;
      int r = (vo.out * (s8)regs[vb + 1]) >> 7;
      mainL = clamp16(mainL + l); mainR = clamp16(mainR + r);
      if (eon & vbit) { echoL = clamp16(echoL + l); echoR = clamp16(echoR + r); }
    }
    endx = new_endx; regs[0x7C] = (u8)endx;
    for (int i = 0; i < 8; i++) { regs[(i << 4) + 8] = (u8)(v[i].env >> 4); regs[(i << 4) + 9] = (u8)(v[i].out >> 8); }

    // echo
    int esa = regs[0x6D] * 0x100;
    if (!echo_offset) echo_length = (regs[0x7D] & 0x0F) * 0x800;
    int eaddr = (esa + echo_offset) & 0xFFFF;
    int inL = (s16)(ram[eaddr] | (ram[(eaddr + 1) & 0xFFFF] << 8));
    int inR = (s16)(ram[(eaddr + 2) & 0xFFFF] | (ram[(eaddr + 3) & 0xFFFF] << 8));
    echo_hist_pos = (echo_hist_pos + 1) & 7;
    echo_hist[echo_hist_pos][0] = inL >> 1;
    echo_hist[echo_hist_pos][1] = inR >> 1;
    int fir[2];
    for (int ch = 0; ch < 2; ch++) {
      int sum = 0;
      for (int t = 0; t < 7; t++) {
        int h = echo_hist[(echo_hist_pos + 1 + t) & 7][ch];   // oldest first
        sum += (h * (s8)regs[(t << 4) + 0x0F]) >> 6;
      }
      sum = (s16)sum;
      sum += (s16)((echo_hist[echo_hist_pos][ch] * (s8)regs[0x7F]) >> 6);
      sum = clamp16(sum);
      fir[ch] = sum & ~1;
    }
    int outL = clamp16(((mainL * (s8)regs[0x0C]) >> 7) + ((fir[0] * (s8)regs[0x2C]) >> 7));
    int outR = clamp16(((mainR * (s8)regs[0x1C]) >> 7) + ((fir[1] * (s8)regs[0x3C]) >> 7));
    int efb = (s8)regs[0x0D];
    int eoL = clamp16(echoL + ((fir[0] * efb) >> 7)) & ~1;
    int eoR = clamp16(echoR + ((fir[1] * efb) >> 7)) & ~1;
    if (!(flg & 0x20)) {
      ram[eaddr] = (u8)eoL; ram[(eaddr + 1) & 0xFFFF] = (u8)(eoL >> 8);
      ram[(eaddr + 2) & 0xFFFF] = (u8)eoR; ram[(eaddr + 3) & 0xFFFF] = (u8)(eoR >> 8);
    }
    echo_offset += 4;
    if (echo_offset >= echo_length) echo_offset = 0;
    if (flg & 0x40) { outL = 0; outR = 0; }
    outLR[0] = (s16)outL; outLR[1] = (s16)outR;
    sample_index++;
  }
};

// ---------------------------------------------------------------- SMP (SPC700)
struct Timer { int period; int div = 0; u8 counter = 0; u8 target = 0; u8 out = 0; bool enabled = false; };

struct Smp {
  u8 ram[0x10000];
  Dsp dsp;
  int a, x, y, sp, psw, pc;
  u8 ports_in[4];
  u8 ctl = 0, dspaddr = 0;
  Timer timers[3];
  bool stopped = false;

  enum { N = 0x80, V = 0x40, P = 0x20, B = 0x10, H = 0x08, I = 0x04, Z = 0x02, C = 0x01 };

  u8 rd(int addr) {
    addr &= 0xFFFF;
    if (addr >= 0xF0 && addr <= 0xFF) {
      switch (addr) {
        case 0xF2: return dspaddr;
        case 0xF3: return dsp.read(dspaddr);
        case 0xF4: case 0xF5: case 0xF6: case 0xF7: return ports_in[addr - 0xF4];
        case 0xFD: case 0xFE: case 0xFF: { Timer &t = timers[addr - 0xFD]; u8 r = t.out & 0x0F; t.out = 0; return r; }
        case 0xF0: case 0xF1: case 0xFA: case 0xFB: case 0xFC: return 0;
        default: return ram[addr];
      }
    }
    if (addr >= 0xFFC0 && (ctl & 0x80)) return IPL_ROM[addr - 0xFFC0];
    return ram[addr];
  }
  void wr(int addr, int data) {
    addr &= 0xFFFF; data &= 0xFF;
    if (addr >= 0xF0 && addr <= 0xFF) {
      switch (addr) {
        case 0xF1:
          for (int i = 0; i < 3; i++) {
            bool en = (data >> i) & 1;
            if (en && !timers[i].enabled) { timers[i].counter = 0; timers[i].out = 0; }
            timers[i].enabled = en;
          }
          if (data & 0x10) { ports_in[0] = ports_in[1] = 0; }
          if (data & 0x20) { ports_in[2] = ports_in[3] = 0; }
          ctl = (u8)data;
          break;
        case 0xF2: dspaddr = (u8)data; break;
        case 0xF3: dsp.write(dspaddr, data); break;
        case 0xFA: case 0xFB: case 0xFC: timers[addr - 0xFA].target = (u8)data; break;
        case 0xF4: case 0xF5: case 0xF6: case 0xF7: break; // output to S-CPU: ignored
        default: break;
      }
      ram[addr] = (u8)data;   // RAM underneath is written too
      return;
    }
    ram[addr] = (u8)data;
  }

  void load(const u8 *f, size_t size) {
    pc = f[0x25] | (f[0x26] << 8); a = f[0x27]; x = f[0x28]; y = f[0x29]; psw = f[0x2A]; sp = f[0x2B];
    memcpy(ram, f + 0x100, 0x10000);
    if (size >= 0x10200) memcpy(ram + 0xFFC0, f + 0x101C0, 64);
    timers[0].period = 128; timers[1].period = 128; timers[2].period = 16;
    ctl = ram[0xF1];
    for (int i = 0; i < 3; i++) {
      timers[i].enabled = (ctl >> i) & 1;
      timers[i].target = ram[0xFA + i];
      timers[i].out = ram[0xFD + i] & 0x0F;
    }
    dspaddr = ram[0xF2];
    for (int i = 0; i < 4; i++) ports_in[i] = ram[0xF4 + i];
    build_gauss();
    dsp.init(ram, f + 0x10100);
  }

  // helpers
  int dp() { return (psw & P) ? 0x100 : 0; }
  int fetch() { int v = rd(pc); pc = (pc + 1) & 0xFFFF; return v; }
  int fetch16() { int lo = fetch(); return lo | (fetch() << 8); }
  void setnz(int v) { psw &= ~(N | Z); if (!(v & 0xFF)) psw |= Z; if (v & 0x80) psw |= N; }
  void push(int v) { wr(0x100 | sp, v); sp = (sp - 1) & 0xFF; }
  int pop() { sp = (sp + 1) & 0xFF; return rd(0x100 | sp); }
  int rd16dp(int d) { return rd(dp() | (d & 0xFF)) | (rd(dp() | ((d + 1) & 0xFF)) << 8); }

  int adc(int a_, int b) {
    int r = a_ + b + (psw & C);
    psw &= ~(V | H | C);
    if (~(a_ ^ b) & (a_ ^ r) & 0x80) psw |= V;
    if ((a_ ^ b ^ r) & 0x10) psw |= H;
    if (r > 0xFF) psw |= C;
    setnz(r);
    return r & 0xFF;
  }
  int sbc(int a_, int b) { return adc(a_, b ^ 0xFF); }
  void cmp(int a_, int b) { int r = a_ - b; psw &= ~C; if (r >= 0) psw |= C; setnz(r & 0xFF); }
  int asl(int v) { psw &= ~C; if (v & 0x80) psw |= C; v = (v << 1) & 0xFF; setnz(v); return v; }
  int lsr(int v) { psw &= ~C; if (v & 1) psw |= C; v >>= 1; setnz(v); return v; }
  int rol(int v) { int c = psw & C; psw &= ~C; if (v & 0x80) psw |= C; v = ((v << 1) | c) & 0xFF; setnz(v); return v; }
  int ror(int v) { int c = psw & C; psw &= ~C; if (v & 1) psw |= C; v = (v >> 1) | (c << 7); setnz(v); return v; }
  int inc(int v) { v = (v + 1) & 0xFF; setnz(v); return v; }
  int dec(int v) { v = (v - 1) & 0xFF; setnz(v); return v; }

  // address modes (return effective address)
  int a_d() { return dp() | fetch(); }
  int a_dx() { return dp() | ((fetch() + x) & 0xFF); }
  int a_dy() { return dp() | ((fetch() + y) & 0xFF); }
  int a_abs() { return fetch16(); }
  int a_absx() { return (fetch16() + x) & 0xFFFF; }
  int a_absy() { return (fetch16() + y) & 0xFFFF; }
  int a_ix() { return dp() | x; }
  int a_idx() { int d = (fetch() + x) & 0xFF; return rd16dp(d); }
  int a_idy() { int d = fetch(); return (rd16dp(d) + y) & 0xFFFF; }

  int branch(bool cond) {
    int r = (s8)fetch();
    if (cond) { pc = (pc + r) & 0xFFFF; return 2; }
    return 0;
  }

  // operations on A with operand value, op index: 0 OR 1 AND 2 EOR 3 CMP 4 ADC 5 SBC
  int alu(int op, int l, int r) {
    switch (op) {
      case 0: l |= r; setnz(l); return l;
      case 1: l &= r; setnz(l); return l;
      case 2: l ^= r; setnz(l); return l;
      case 3: cmp(l, r); return l;
      case 4: return adc(l, r);
      default: return sbc(l, r);
    }
  }

  int step() {
    static const u8 cyc[256] = {
      2,8,4,5,3,4,3,6,2,6,5,4,5,4,6,8,
      2,8,4,5,4,5,5,6,5,5,6,5,2,2,4,6,
      2,8,4,5,3,4,3,6,2,6,5,4,5,4,5,4,
      2,8,4,5,4,5,5,6,5,5,6,5,2,2,3,8,
      2,8,4,5,3,4,3,6,2,6,4,4,5,4,6,6,
      2,8,4,5,4,5,5,6,5,5,4,5,2,2,4,3,
      2,8,4,5,3,4,3,6,2,6,4,4,5,4,5,5,
      2,8,4,5,4,5,5,6,5,5,5,5,2,2,3,6,
      2,8,4,5,3,4,3,6,2,6,5,4,5,2,4,5,
      2,8,4,5,4,5,5,6,5,5,5,5,2,2,12,5,
      3,8,4,5,3,4,3,6,2,6,4,4,5,2,4,4,
      2,8,4,5,4,5,5,6,5,5,5,5,2,2,3,4,
      3,8,4,5,4,5,4,7,2,5,6,4,5,2,4,9,
      2,8,4,5,5,6,6,7,4,5,5,5,2,2,6,3,
      2,8,4,5,3,4,3,6,2,4,5,3,4,3,4,3,
      2,8,4,5,4,5,5,6,3,4,5,4,2,2,4,3 };
    if (stopped) return 2;
    int op = fetch();
    int c = cyc[op];
    int lo = op & 0x0F, hi = op >> 4;
    // column 1: TCALL
    if (lo == 1) { push(pc >> 8); push(pc & 0xFF); int vec = 0xFFDE - hi * 2; pc = rd(vec) | (rd(vec + 1) << 8); return c; }
    if (lo == 2) { int ad = a_d(); int bit = 1 << (hi >> 1); int m = rd(ad); if (hi & 1) m &= ~bit; else m |= bit; wr(ad, m); return c; }
    if (lo == 3) { int ad = a_d(); int m = rd(ad); int bit = 1 << (hi >> 1); bool set = m & bit; c += branch((hi & 1) ? !set : set); return c; }
    // ALU block rows 0..B, columns 4..9
    if (hi <= 0xB && lo >= 4 && lo <= 9) {
      int opn = hi >> 1;   // 0 OR,1 AND,2 EOR,3 CMP,4 ADC,5 SBC
      bool odd = hi & 1;
      if (!odd) {
        switch (lo) {
          case 4: a = alu(opn, a, rd(a_d())); break;
          case 5: a = alu(opn, a, rd(a_abs())); break;
          case 6: a = alu(opn, a, rd(a_ix())); break;
          case 7: a = alu(opn, a, rd(a_idx())); break;
          case 8: a = alu(opn, a, fetch()); break;
          case 9: { int s = rd(a_d()); int ad = a_d(); int r = alu(opn, rd(ad), s); if (opn != 3) wr(ad, r); break; }
        }
      } else {
        switch (lo) {
          case 4: a = alu(opn, a, rd(a_dx())); break;
          case 5: a = alu(opn, a, rd(a_absx())); break;
          case 6: a = alu(opn, a, rd(a_absy())); break;
          case 7: a = alu(opn, a, rd(a_idy())); break;
          case 8: { int imm = fetch(); int ad = a_d(); int r = alu(opn, rd(ad), imm); if (opn != 3) wr(ad, r); break; }
          case 9: { int s = rd(dp() | y); int ad = dp() | x; int r = alu(opn, rd(ad), s); if (opn != 3) wr(ad, r); break; }
        }
      }
      return c;
    }
    switch (op) {
      case 0x00: break;
      case 0x10: c += branch(!(psw & N)); break;
      case 0x30: c += branch(psw & N); break;
      case 0x50: c += branch(!(psw & V)); break;
      case 0x70: c += branch(psw & V); break;
      case 0x90: c += branch(!(psw & C)); break;
      case 0xB0: c += branch(psw & C); break;
      case 0xD0: c += branch(!(psw & Z)); break;
      case 0xF0: c += branch(psw & Z); break;
      case 0x2F: branch(true); break;
      case 0x20: psw &= ~P; break;
      case 0x40: psw |= P; break;
      case 0x60: psw &= ~C; break;
      case 0x80: psw |= C; break;
      case 0xA0: psw |= I; break;
      case 0xC0: psw &= ~I; break;
      case 0xE0: psw &= ~(V | H); break;
      case 0xED: psw ^= C; break;
      // OR1/AND1/EOR1/MOV1/NOT1
      case 0x0A: case 0x2A: case 0x4A: case 0x6A: case 0x8A: case 0xAA: case 0xCA: case 0xEA: {
        int w = fetch16(); int ad = w & 0x1FFF; int bit = w >> 13; int m = rd(ad); int b = (m >> bit) & 1;
        switch (op) {
          case 0x0A: if (b) psw |= C; break;
          case 0x2A: if (!b) psw |= C; break;
          case 0x4A: if (!b) psw &= ~C; break;
          case 0x6A: if (b) psw &= ~C; break;
          case 0x8A: if (b) psw ^= C; break;
          case 0xAA: psw = (psw & ~C) | b; break;
          case 0xCA: m = (m & ~(1 << bit)) | ((psw & C) << bit); wr(ad, m); break;
          case 0xEA: m ^= (1 << bit); wr(ad, m); break;
        }
        break;
      }
      // shifts
      case 0x0B: { int ad = a_d(); wr(ad, asl(rd(ad))); break; }
      case 0x0C: { int ad = a_abs(); wr(ad, asl(rd(ad))); break; }
      case 0x1B: { int ad = a_dx(); wr(ad, asl(rd(ad))); break; }
      case 0x1C: a = asl(a); break;
      case 0x2B: { int ad = a_d(); wr(ad, rol(rd(ad))); break; }
      case 0x2C: { int ad = a_abs(); wr(ad, rol(rd(ad))); break; }
      case 0x3B: { int ad = a_dx(); wr(ad, rol(rd(ad))); break; }
      case 0x3C: a = rol(a); break;
      case 0x4B: { int ad = a_d(); wr(ad, lsr(rd(ad))); break; }
      case 0x4C: { int ad = a_abs(); wr(ad, lsr(rd(ad))); break; }
      case 0x5B: { int ad = a_dx(); wr(ad, lsr(rd(ad))); break; }
      case 0x5C: a = lsr(a); break;
      case 0x6B: { int ad = a_d(); wr(ad, ror(rd(ad))); break; }
      case 0x6C: { int ad = a_abs(); wr(ad, ror(rd(ad))); break; }
      case 0x7B: { int ad = a_dx(); wr(ad, ror(rd(ad))); break; }
      case 0x7C: a = ror(a); break;
      // inc/dec
      case 0x8B: { int ad = a_d(); wr(ad, dec(rd(ad))); break; }
      case 0x8C: { int ad = a_abs(); wr(ad, dec(rd(ad))); break; }
      case 0x9B: { int ad = a_dx(); wr(ad, dec(rd(ad))); break; }
      case 0x9C: a = dec(a); break;
      case 0xAB: { int ad = a_d(); wr(ad, inc(rd(ad))); break; }
      case 0xAC: { int ad = a_abs(); wr(ad, inc(rd(ad))); break; }
      case 0xBB: { int ad = a_dx(); wr(ad, inc(rd(ad))); break; }
      case 0xBC: a = inc(a); break;
      case 0x1D: x = dec(x); break;
      case 0x3D: x = inc(x); break;
      case 0xDC: y = dec(y); break;
      case 0xFC: y = inc(y); break;
      // push/pop
      case 0x0D: push(psw); break;
      case 0x2D: push(a); break;
      case 0x4D: push(x); break;
      case 0x6D: push(y); break;
      case 0x8E: psw = pop(); break;
      case 0xAE: a = pop(); break;
      case 0xCE: x = pop(); break;
      case 0xEE: y = pop(); break;
      // test-and-set
      case 0x0E: { int ad = a_abs(); int m = rd(ad); setnz((a - m) & 0xFF); wr(ad, m | a); break; }
      case 0x4E: { int ad = a_abs(); int m = rd(ad); setnz((a - m) & 0xFF); wr(ad, m & ~a); break; }
      // jumps / calls
      case 0x0F: { push(pc >> 8); push(pc & 0xFF); push(psw); psw |= B; psw &= ~I; pc = rd(0xFFDE) | (rd(0xFFDF) << 8); break; }
      case 0x1F: { int ad = a_absx(); pc = rd(ad) | (rd((ad + 1) & 0xFFFF) << 8); break; }
      case 0x5F: pc = fetch16(); break;
      case 0x3F: { int t = fetch16(); push(pc >> 8); push(pc & 0xFF); pc = t; break; }
      case 0x4F: { int u = fetch(); push(pc >> 8); push(pc & 0xFF); pc = 0xFF00 | u; break; }
      case 0x6F: { int l = pop(); int h = pop(); pc = l | (h << 8); break; }
      case 0x7F: { psw = pop(); int l = pop(); int h = pop(); pc = l | (h << 8); break; }
      // compare index regs
      case 0x1E: cmp(x, rd(a_abs())); break;
      case 0x3E: cmp(x, rd(a_d())); break;
      case 0xC8: cmp(x, fetch()); break;
      case 0x5E: cmp(y, rd(a_abs())); break;
      case 0x7E: cmp(y, rd(a_d())); break;
      case 0xAD: cmp(y, fetch()); break;
      // CBNE / DBNZ
      case 0x2E: { int m = rd(a_d()); c += branch(a != m); break; }
      case 0xDE: { int m = rd(a_dx()); c += branch(a != m); break; }
      case 0x6E: { int ad = a_d(); int m = (rd(ad) - 1) & 0xFF; wr(ad, m); c += branch(m != 0); break; }
      case 0xFE: { y = (y - 1) & 0xFF; c += branch(y != 0); break; }
      // 16-bit
      case 0x1A: case 0x3A: { int d = fetch(); int w = rd16dp(d); w = (w + (op == 0x3A ? 1 : -1)) & 0xFFFF;
                   wr(dp() | d, w & 0xFF); wr(dp() | ((d + 1) & 0xFF), w >> 8);
                   psw &= ~(N | Z); if (!w) psw |= Z; if (w & 0x8000) psw |= N; break; }
      case 0x5A: { int w = rd16dp(fetch()); int ya = (y << 8) | a; int r = ya - w; psw &= ~(N | Z | C); if (r >= 0) psw |= C;
                   r &= 0xFFFF; if (!r) psw |= Z; if (r & 0x8000) psw |= N; break; }
      case 0x7A: case 0x9A: {
        int w = rd16dp(fetch()); int ya = (y << 8) | a; int r;
        psw &= ~(N | Z | C | V | H);
        if (op == 0x7A) {
          r = ya + w;
          if (r > 0xFFFF) psw |= C;
          if (~(ya ^ w) & (ya ^ r) & 0x8000) psw |= V;
          if ((ya ^ w ^ r) & 0x1000) psw |= H;
        } else {
          r = ya - w;
          if (r >= 0) psw |= C;
          if ((ya ^ w) & (ya ^ r) & 0x8000) psw |= V;
          if (!((ya ^ w ^ r) & 0x1000)) psw |= H;
        }
        r &= 0xFFFF; if (!r) psw |= Z; if (r & 0x8000) psw |= N;
        a = r & 0xFF; y = r >> 8; break;
      }
      case 0xBA: { int w = rd16dp(fetch()); a = w & 0xFF; y = w >> 8; psw &= ~(N | Z); if (!w) psw |= Z; if (w & 0x8000) psw |= N; break; }
      case 0xDA: { int d = fetch(); wr(dp() | d, a); wr(dp() | ((d + 1) & 0xFF), y); break; }
      case 0xCF: { int r = y * a; a = r & 0xFF; y = r >> 8; setnz(y); break; }
      case 0x9E: {
        unsigned ya = y * 0x100 + a;
        psw &= ~(H | V);
        if ((y & 15) >= (x & 15)) psw |= H;
        if (y >= x) psw |= V;
        if ((unsigned)y < (unsigned)x * 2) { a = ya / x; y = ya - a * x; }
        else { a = 255 - (ya - x * 0x200) / (256 - x); y = x + (ya - x * 0x200) % (256 - x); }
        a &= 0xFF; y &= 0xFF; setnz(a); break;
      }
      case 0x9F: a = ((a >> 4) | (a << 4)) & 0xFF; setnz(a); break;
      case 0xDF: { if ((psw & C) || a > 0x99) { a += 0x60; psw |= C; } if ((psw & H) || (a & 0x0F) > 9) a += 6; a &= 0xFF; setnz(a); break; }
      case 0xBE: { if (!(psw & C) || a > 0x99) { a -= 0x60; psw &= ~C; } if (!(psw & H) || (a & 0x0F) > 9) a -= 6; a &= 0xFF; setnz(a); break; }
      // MOV
      case 0x5D: x = a; setnz(x); break;
      case 0x7D: a = x; setnz(a); break;
      case 0xDD: a = y; setnz(a); break;
      case 0xFD: y = a; setnz(y); break;
      case 0x9D: x = sp; setnz(x); break;
      case 0xBD: sp = x; break;
      case 0x8D: y = fetch(); setnz(y); break;
      case 0xCD: x = fetch(); setnz(x); break;
      case 0xE8: a = fetch(); setnz(a); break;
      case 0x8F: { int imm = fetch(); int ad = a_d(); wr(ad, imm); break; }
      case 0xFA: { int s = rd(a_d()); int ad = a_d(); wr(ad, s); break; }
      case 0xAF: wr(dp() | x, a); x = (x + 1) & 0xFF; break;
      case 0xBF: a = rd(dp() | x); x = (x + 1) & 0xFF; setnz(a); break;
      case 0xC4: wr(a_d(), a); break;
      case 0xC5: wr(a_abs(), a); break;
      case 0xC6: wr(a_ix(), a); break;
      case 0xC7: wr(a_idx(), a); break;
      case 0xC9: wr(a_abs(), x); break;
      case 0xCB: wr(a_d(), y); break;
      case 0xCC: wr(a_abs(), y); break;
      case 0xD4: wr(a_dx(), a); break;
      case 0xD5: wr(a_absx(), a); break;
      case 0xD6: wr(a_absy(), a); break;
      case 0xD7: wr(a_idy(), a); break;
      case 0xD8: wr(a_d(), x); break;
      case 0xD9: wr(a_dy(), x); break;
      case 0xDB: wr(a_dx(), y); break;
      case 0xE4: a = rd(a_d()); setnz(a); break;
      case 0xE5: a = rd(a_abs()); setnz(a); break;
      case 0xE6: a = rd(a_ix()); setnz(a); break;
      case 0xE7: a = rd(a_idx()); setnz(a); break;
      case 0xE9: x = rd(a_abs()); setnz(x); break;
      case 0xEB: y = rd(a_d()); setnz(y); break;
      case 0xEC: y = rd(a_abs()); setnz(y); break;
      case 0xF4: a = rd(a_dx()); setnz(a); break;
      case 0xF5: a = rd(a_absx()); setnz(a); break;
      case 0xF6: a = rd(a_absy()); setnz(a); break;
      case 0xF7: a = rd(a_idy()); setnz(a); break;
      case 0xF8: x = rd(a_d()); setnz(x); break;
      case 0xF9: x = rd(a_dy()); setnz(x); break;
      case 0xFB: y = rd(a_dx()); setnz(y); break;
      case 0xEF: case 0xFF: stopped = true; pc = (pc - 1) & 0xFFFF; break;
      default:
        fprintf(stderr, "unhandled opcode %02X at %04X\n", op, (pc - 1) & 0xFFFF);
        break;
    }
    return c;
  }

  void tick_timers(int cycles) {
    for (int i = 0; i < 3; i++) {
      Timer &t = timers[i];
      t.div += cycles;
      while (t.div >= t.period) {
        t.div -= t.period;
        if (t.enabled) {
          t.counter++;
          if (t.counter == t.target) { t.counter = 0; t.out = (t.out + 1) & 0x0F; }
        }
      }
    }
  }
};

static void put32(FILE *f, u32 v) { fputc(v & 255, f); fputc((v >> 8) & 255, f); fputc((v >> 16) & 255, f); fputc(v >> 24, f); }
static void put16(FILE *f, int v) { fputc(v & 255, f); fputc((v >> 8) & 255, f); }

int main(int argc, char **argv) {
  if (argc < 4) { fprintf(stderr, "usage: spcrender in.spc out.wav seconds [events.txt]\n"); return 1; }
  FILE *f = fopen(argv[1], "rb");
  if (!f) { fprintf(stderr, "cannot open %s\n", argv[1]); return 1; }
  std::vector<u8> data(0x10200, 0);
  size_t n = fread(data.data(), 1, data.size(), f); fclose(f);
  if (n < 0x10180 || memcmp(data.data(), "SNES-SPC700 Sound File Data", 27) != 0) { fprintf(stderr, "not an SPC file\n"); return 1; }
  static Smp smp;
  smp.load(data.data(), n);
  double secs = atof(argv[3]);
  long long total = (long long)(secs * 32000);
  if (argc >= 5) smp.dsp.ev = fopen(argv[4], "w");
  FILE *envlog = argc >= 6 ? fopen(argv[5], "w") : nullptr;   // debug: envelopes every 16 samples
  FILE *o = fopen(argv[2], "wb");
  if (!o) { fprintf(stderr, "cannot write %s\n", argv[2]); return 1; }
  u32 bytes = (u32)(total * 4);
  fwrite("RIFF", 1, 4, o); put32(o, 36 + bytes); fwrite("WAVEfmt ", 1, 8, o); put32(o, 16); put16(o, 1); put16(o, 2);
  put32(o, 32000); put32(o, 128000); put16(o, 4); put16(o, 16); fwrite("data", 1, 4, o); put32(o, bytes);
  std::vector<s16> buf; buf.reserve(8192);
  int cyc = 0;
  for (long long s = 0; s < total; s++) {
    while (cyc < 32) { int c = smp.step(); smp.tick_timers(c); cyc += c; }
    cyc -= 32;
    s16 lr[2];
    smp.dsp.sample(lr);
    if (envlog && (s & 15) == 0) {
      fprintf(envlog, "%lld", s);
      for (int i = 0; i < 8; i++) fprintf(envlog, " %d", smp.dsp.v[i].env);
      fputc(10, envlog);
    }
    buf.push_back(lr[0]); buf.push_back(lr[1]);
    if (buf.size() >= 8192) { fwrite(buf.data(), 2, buf.size(), o); buf.clear(); }
  }
  fwrite(buf.data(), 2, buf.size(), o);
  fclose(o);
  if (smp.dsp.ev) fclose(smp.dsp.ev);
  if (envlog) fclose(envlog);
  return 0;
}
