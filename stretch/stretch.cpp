// Stretches and transposes sound that comes in portions. docs/specs/stretch-interface.md says what the functions do, and
// docs/design/stretch-design.md why the stages are these.
#include "signalsmith-stretch/signalsmith-stretch.h"
#include <vector>

using std::max; using std::min; using std::vector;
using Sound = vector<vector<float>>;
struct Point { double out, in; };

/** Takes sound in order and gives what it makes to the next stage. Before and after the sound there is silence. */
struct Stage {
  Stage *next = nullptr;
  virtual void add(const Sound &x, size_t n) = 0;
  virtual void end() = 0;
  virtual ~Stage() {}
};

/** Samples that a stage may still need, by their number in the sound. */
struct Held {
  Sound all; long first = 0, count = 0;
  Held(int channels) { all.resize(channels); }
  long last() const { return first + count; }
  void add(const Sound &x, size_t n) {
    for (size_t c = 0; c < all.size(); c++) { all[c].resize(count + n); memcpy(all[c].data() + count, x[c].data(), n * sizeof(float)); }
    count += n;
  }
  void drop(long before) {
    long n = min(max(before - first, 0L), count);
    // Moving everything for a few samples would take longer than all the rest.
    if (n < 65536 && n < count) return;
    for (auto &c : all) memmove(c.data(), c.data() + n, (count - n) * sizeof(float));
    first += n; count -= n;
  }
  void read(size_t channel, long from, size_t n, float *to) const {
    const float *x = all[channel].data();
    for (size_t i = 0; i < n; i++) { long at = from + long(i) - first; to[i] = at >= 0 && at < count ? x[at] : 0; }
  }
};

/** Changes the length and keeps the pitch. Makes the samples from `begin` to `end`; `points` say where they are in the sound that comes in. */
class Time : public Stage {
  signalsmith::stretch::SignalsmithStretch<float> engine{1L};
  vector<Point> points; size_t part = 0;
  Held held; Sound in, out; vector<float *> to, from;
  long begin, stop, at, lead, fed; int step;
  double place(double k) {
    while (part + 2 < points.size() && k >= points[part + 1].out) part++;
    const Point &a = points[part], &b = points[part + 1];
    return a.in + (k - a.out) * (b.in - a.in) / (b.out - a.out);
  }
  void run(bool over) {
    for (; at < stop; at += step) {
      long want = long(std::round(place(double(at + engine.outputLatency())))) + engine.inputLatency();
      if (want > held.last() && !over) return;
      size_t n = max(want - fed, 0L);
      for (size_t c = 0; c < in.size(); c++) { in[c].resize(n); held.read(c, fed, n, in[c].data()); from[c] = in[c].data(); to[c] = out[c].data(); }
      // What a block needs lies in the engine before the block begins.
      engine.process(from.data(), int(n), to.data(), 0);
      engine.process(from.data(), 0, to.data(), step);
      fed += n; held.drop(fed);
      long skip = max(begin - at, 0L), made = min(stop - at, long(step)) - skip;
      if (made <= 0) continue;
      if (skip) for (auto &c : out) memmove(c.data(), c.data() + skip, made * sizeof(float));
      next->add(out, made);
    }
  }
public:
  Time(int channels, float rate, const vector<Point> &points, long begin, long stop) : points(points), held(channels), begin(begin), stop(stop) {
    // Blocks lie half as far apart as the library has them. Further apart, a stroke comes twice.
    engine.configure(channels, int(rate * 0.12), int(rate * 0.015));
    step = engine.intervalSamples();
    // Blocks that begin before the first sample still reach into it.
    lead = (engine.blockSamples() + engine.outputLatency()) / step + 1;
    at = begin - lead * step;
    fed = long(std::round(place(double(at)))) - engine.seekLength();
    in.resize(channels); out.resize(channels); to.resize(channels); from.resize(channels);
    for (auto &c : out) c.resize(step);
  }
  void add(const Sound &x, size_t n) override { held.add(x, n); run(false); }
  void end() override { run(true); next->end(); }
};

/** Reads the sound `factor` times as fast, between the samples too. Its first sample is number -`WIDE` of the sound that belongs to it. */
class Pitch : public Stage {
  static constexpr int SIDE = 32, PARTS = 512;
  double factor; long wide, at = 0, stop; vector<float> table; Held held; Sound out;
  static double bessel(double x) { double sum = 1, part = 1; for (int k = 1; part > sum * 1e-15; k++) { part *= (x / (2 * k)) * (x / (2 * k)); sum += part; } return sum; }
  static double cut(double factor) { return (factor > 1 ? 1 / factor : 1) * 0.95; }
  void run(bool over) {
    size_t n = 0;
    for (auto &c : out) c.resize(1024);
    for (; at < stop; at++) {
      double x = at * factor, down = std::floor(x), part = (x - down) * PARTS;
      long i = long(down) - wide + 1;
      if (i + 2 * wide > held.last()) { if (!over) break; }
      const float *a = table.data() + size_t(part) * 2 * wide, *b = a + 2 * wide;
      float mix = float(part - std::floor(part));
      for (size_t c = 0; c < out.size(); c++) {
        float sum = 0;
        if (i >= held.first && i + 2 * wide <= held.last()) { const float *y = held.all[c].data() + (i - held.first); for (long j = 0; j < 2 * wide; j++) sum += y[j] * (a[j] + (b[j] - a[j]) * mix); }
        else for (long j = 0; j < 2 * wide; j++) { float y; held.read(c, i + j, 1, &y); sum += y * (a[j] + (b[j] - a[j]) * mix); }
        out[c][n] = sum;
      }
      if (++n == 1024) { next->add(out, n); n = 0; }
    }
    if (n) next->add(out, n);
    held.drop(long(std::floor(at * factor)) - wide + 1);
  }
public:
  /** Samples that it needs on each side of one. */
  static long reach(double factor) { return long(std::ceil(SIDE / cut(factor))); }
  Pitch(int channels, double factor, long stop) : factor(factor), wide(reach(factor)), stop(stop), held(channels) {
    held.first = -wide;
    out.resize(channels);
    table.resize((PARTS + 1) * 2 * wide);
    double top = bessel(9), c = cut(factor);
    for (int q = 0; q <= PARTS; q++) {
      float *row = table.data() + q * 2 * wide; double sum = 0;
      for (long j = 0; j < 2 * wide; j++) {
        double d = double(q) / PARTS + wide - 1 - j, x = d / wide, v = std::abs(x) >= 1 ? 0 : (std::abs(d) < 1e-9 ? c : sin(M_PI * d * c) / (M_PI * d)) * bessel(9 * std::sqrt(1 - x * x)) / top;
        row[j] = float(v); sum += v;
      }
      for (long j = 0; j < 2 * wide; j++) row[j] = float(row[j] / sum);
    }
  }
  void add(const Sound &x, size_t n) override { held.add(x, n); run(false); }
  void end() override { run(true); next->end(); }
};

/** Moves the envelope of the spectrum by `factor` and leaves its partials where they are. */
class Formant : public Stage {
  using Transform = signalsmith::linear::DynamicSTFT<float>;
  Transform stft; signalsmith::linear::RealFFT<float> fft;
  double rate, factor; int channels, step, bands, filled = 0; long skip;
  vector<float> power, line, gain, some; vector<std::complex<float>> flat; vector<float> lags; Sound out;
  struct Peak { float at, level; };
  vector<Peak> peaks;

  /** Bins between the partials, or 0 when there is no pitch. */
  float spacing() {
    size_t size = fft.size();
    for (auto &v : flat) v = 0;
    float sum = 0;
    for (int b = 1; b < bands; b++) { float v = std::sqrt(std::sqrt(power[b])); flat[b] = v; sum += 2 * v; }
    if (sum <= 0) return 0;
    fft.ifft(flat.data(), lags.data());
    int from = int(rate / 1000), to = min(int(rate / 55), int(size / 2) - 2);
    float most = 0;
    for (int i = from; i < to; i++) most = max(most, lags[i]);
    if (most < 0.25f * sum) return 0;
    // Two periods look the same as one.
    for (int i = from; i < to; i++) if (lags[i] >= 0.85f * most && lags[i] >= lags[i - 1] && lags[i] >= lags[i + 1]) {
      float a = lags[i - 1], b = lags[i], c = lags[i + 1], d = a - 2 * b + c;
      return float(size) / (i + (d < 0 ? 0.5f * (a - c) / d : 0));
    }
    return 0;
  }
  /** The level of the envelope in each bin, in natural logarithms of the power. */
  float envelope() {
    float wide = spacing();
    if (wide < 2.5f) wide = float(200 / rate * fft.size());
    float most = 0;
    for (int b = 0; b < bands; b++) most = max(most, power[b]);
    // 110 dB below the loudest there is only noise.
    float least = most * 1e-11f + 1e-24f;
    peaks.resize(0);
    for (int h = 1; (h + 0.5f) * wide < bands - 1; h++) {
      int a = max(1, int((h - 0.5f) * wide)), b = int((h + 0.5f) * wide), top = a;
      for (int i = a; i < b; i++) if (power[i] > power[top]) top = i;
      float l = float(log(power[top - 1] + least)), m = float(log(power[top] + least)), r = float(log(power[top + 1] + least)), d = l - 2 * m + r, x = d < -1e-6f ? min(max(0.5f * (l - r) / d, -0.5f), 0.5f) : 0;
      peaks.push_back({ top + x, m - 0.25f * (l - r) * x });
    }
    size_t n = peaks.size();
    if (n < 2) return 0;
    // One partial alone tells nothing of an envelope.
    Peak top = peaks[0]; float other = -1e9f;
    for (auto &p : peaks) if (p.level > top.level) top = p;
    for (auto &p : peaks) {
      double d = std::abs(p.at - top.at);
      if (d < 1) continue;
      // What the window lets through of the strongest one is no partial.
      double leak = d < 2 ? 0 : 1 - 2 * log(d * (d * d - 1));
      if (p.level - top.level > leak) other = max(other, p.level - top.level);
    }
    // All of it from 30 dB below the strongest one, and nothing from 50 dB.
    float sure = min(max((other + 11.5f) / 4.6f, 0.0f), 1.0f);
    // A partial of its own is no formant: the envelope falls by at most this much from peak to peak.
    auto fall = [](float a, float b) { return 35.0f * float(log(b / a)) / 0.6931f; };
    for (size_t i = 1; i < n; i++) peaks[i].level = max(peaks[i].level, peaks[i - 1].level - fall(peaks[i - 1].at, peaks[i].at));
    for (size_t i = n - 1; i-- > 0;) peaks[i].level = max(peaks[i].level, peaks[i + 1].level - fall(peaks[i].at, peaks[i + 1].at));
    size_t p = 0;
    for (int b = 0; b < bands; b++) {
      if (b <= peaks[0].at) { line[b] = peaks[0].level; continue; }
      if (b >= peaks[n - 1].at) { line[b] = peaks[n - 1].level; continue; }
      while (b >= peaks[p + 1].at) p++;
      const Peak &k = peaks[p ? p - 1 : 0], &l = peaks[p], &r = peaks[p + 1], &s = peaks[min(p + 2, n - 1)];
      float w = r.at - l.at, u = (b - l.at) / w, v = u * u, x = v * u, m = (r.level - k.level) / (r.at - k.at) * w, o = (s.level - l.level) / (s.at - l.at) * w;
      line[b] = (2 * x - 3 * v + 1) * l.level + (x - 2 * v + u) * m + (3 * v - 2 * x) * r.level + (x - v) * o;
    }
    return sure;
  }
  void block() {
    stft.analyse();
    for (auto &v : power) v = 0;
    for (int c = 0; c < channels; c++) { auto *x = stft.spectrum(c); power[0] += x[0].real() * x[0].real(); for (int b = 1; b < bands; b++) power[b] += x[b].real() * x[b].real() + x[b].imag() * x[b].imag(); }
    float sure = envelope();
    double before = 0, after = 0;
    for (int b = 0; b < bands; b++) {
      float at = min(float(b / factor), float(bands - 1)); int i = min(int(at), bands - 2);
      float level = line[i] + (line[i + 1] - line[i]) * (at - i) - line[b];
      gain[b] = sure > 0 ? float(exp(0.5 * sure * min(max(level, -20.0f), 20.0f))) : 1;
      before += power[b]; after += power[b] * gain[b] * gain[b];
    }
    // It stays as loud as it was.
    float same = after > 1e-30 ? float(std::sqrt(before / after)) : 1;
    for (int c = 0; c < channels; c++) { auto *x = stft.spectrum(c); for (int b = 0; b < bands; b++) x[b] = x[b] * (gain[b] * same); }
    stft.synthesise();
  }
  void take(const Sound *x, size_t n) {
    for (size_t i = 0; i < n;) {
      size_t m = min(n - i, size_t(step - filled));
      for (int c = 0; c < channels; c++) { if (x) stft.writeInput(c, m, (*x)[c].data() + i); else { some.assign(m, 0.0f); stft.writeInput(c, m, some.data()); } }
      stft.moveInput(m);
      filled += int(m); i += m;
      if (filled < step) continue;
      filled = 0;
      block();
      for (int c = 0; c < channels; c++) stft.readOutput(c, step, out[c].data());
      stft.moveOutput(step);
      long from = min(skip, long(step));
      skip -= from;
      if (from == step) continue;
      if (from) for (auto &c : out) memmove(c.data(), c.data() + from, (step - from) * sizeof(float));
      next->add(out, step - from);
    }
  }
public:
  Formant(int channels, double rate, double factor) : rate(rate), factor(factor), channels(channels), step(int(rate * 0.02)) {
    stft.configure(channels, channels, step * 4);
    stft.setInterval(step, stft.kaiser);
    // Loud low partials leak less into the weak high ones than with the windows of the library.
    for (int i = 0; i < step * 4; i++) stft.analysisWindow()[i] = stft.synthesisWindow()[i] = float(0.5 - 0.5 * cos(2 * M_PI * i / (step * 4)));
    stft.analysisOffset(step * 2); stft.synthesisOffset(step * 2);
    stft.reset(0.1f);
    fft.resize(stft.fftSamples());
    bands = int(stft.bands());
    power.resize(bands); line.resize(bands); gain.resize(bands); flat.resize(bands); lags.resize(stft.fftSamples()); out.resize(channels);
    for (auto &c : out) c.resize(step);
    skip = long(stft.latency()) - step;
  }
  void add(const Sound &x, size_t n) override { take(&x, n); }
  void end() override { take(nullptr, stft.latency() + step); next->end(); }
};

/** The samples that wait to be read: exactly `left` from the first one on. */
struct Last : Stage {
  Sound all; size_t count = 0; long left;
  Last(int channels, long frames) : left(frames) { all.resize(channels); }
  void add(const Sound &x, size_t n) override {
    n = size_t(min(long(n), left)); left -= long(n);
    for (size_t c = 0; c < all.size(); c++) { all[c].resize(count + n); memcpy(all[c].data() + count, x[c].data(), n * sizeof(float)); }
    count += n;
  }
  void end() override { for (auto &c : all) { c.resize(count); for (; long(c.size()) < long(count) + left;) c.push_back(0); } count += left; left = 0; }
};

struct Stretch {
  vector<Stage *> stages; Last *last; Sound in; vector<float> taken;
  void put(Stage *s) { if (stages.size()) stages.back()->next = s; stages.push_back(s); }
  ~Stretch() { for (auto *s : stages) delete s; }
};

#define EXPORT(name) extern "C" __attribute__((export_name(#name)))
EXPORT(alloc) void *alloc(size_t n) { return malloc(n); }
EXPORT(release) void release(void *p) { free(p); }

EXPORT(stretch_new) Stretch *stretch_new(int channels, double rate, double frames, const Point *map, int count, double transpose, double formant) {
  if (channels < 1 || channels > 2 || !(rate >= 8000 && rate <= 384000) || !(frames >= 1 && frames <= 536870912.0) || count < 2 || !(transpose >= 0.5 && transpose <= 2) || !(formant >= 0.5 && formant <= 2)) return nullptr;
  double most = 0; bool same = true;
  for (int i = 0; i + 1 < count; i++) {
    double wide = map[i + 1].out - map[i].out, use = map[i + 1].in - map[i].in, ratio = wide / use;
    if (!(wide > 0 && use > 0 && ratio > 0.49 && ratio < 2.05)) return nullptr;
    most = max(most, ratio);
    if (std::abs(ratio - 1) > 1e-9) same = false;
  }
  if (std::abs(map[0].in - map[0].out) > 1e-6) same = false;
  Stretch *s = new Stretch;
  s->in.resize(channels);
  // Beyond twice the length the library blurs the phases, so that is done in two turns.
  double total = most * transpose, first = total > 1.95 ? std::sqrt(total) : 1;
  bool turns = std::abs(transpose - 1) > 1e-9;
  long wide = turns ? Pitch::reach(transpose) : 0, end = turns ? long(std::ceil(frames * transpose)) + wide + 1 : long(frames);
  // First, while weak partials are as clean as they came. `Pitch` moves the envelope too, which this makes up for.
  if (std::abs(formant / transpose - 1) > 1e-9) s->put(new Formant(channels, rate, formant / transpose));
  if (!same || turns) {
    vector<Point> points;
    for (int i = 0; i < count; i++) points.push_back({ map[i].out * transpose, map[i].in * first });
    if (first > 1) { vector<Point> even; even.push_back({ 0, 0 }); even.push_back({ first, 1 }); s->put(new Time(channels, float(rate), even, 0, long(std::ceil(points.back().in)) + long(rate))); }
    s->put(new Time(channels, float(rate), points, -wide, end));
  }
  if (turns) s->put(new Pitch(channels, transpose, long(frames)));
  s->put(s->last = new Last(channels, long(frames)));
  return s;
}
/** Room for `frames` samples of each channel, one channel behind the other. */
EXPORT(stretch_room) float *stretch_room(Stretch *s, int frames) { s->taken.resize(s->in.size() * size_t(frames)); return s->taken.data(); }
EXPORT(stretch_write) void stretch_write(Stretch *s, int frames) {
  for (size_t c = 0; c < s->in.size(); c++) { s->in[c].resize(frames); memcpy(s->in[c].data(), s->taken.data() + c * frames, frames * sizeof(float)); }
  s->stages[0]->add(s->in, frames);
}
EXPORT(stretch_end) void stretch_end(Stretch *s) { s->stages[0]->end(); }
EXPORT(stretch_made) int stretch_made(Stretch *s) { return int(s->last->count); }
EXPORT(stretch_samples) const float *stretch_samples(Stretch *s, int channel) { return s->last->all[channel].data(); }
EXPORT(stretch_clear) void stretch_clear(Stretch *s) { s->last->count = 0; }
