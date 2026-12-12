#include "mondj/sectionanalysis.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdio>
#include <limits>
#include <numeric>
#include <set>

namespace mondj {
namespace {

using vecd = std::vector<double>;
using veci = std::vector<int>;
using mat = std::vector<vecd>; // [ligne][colonne]

constexpr double kPi = 3.14159265358979323846;
constexpr int kHop = 128;
constexpr int kNfft = 2048;
constexpr int kBins = kNfft / 2 + 1;
constexpr double kFps = kAnalysisSampleRate / kHop;
constexpr int kBands = 48;

inline int iround(double x) {
    return static_cast<int>(std::lround(x));
}
inline int sz(const vecd& v) {
    return static_cast<int>(v.size());
}

// ------------------------------------------------------------ outils numeriques
double percentile(vecd v, double q) {
    if (v.empty()) {
        return 0.0;
    }
    std::sort(v.begin(), v.end());
    const double pos = q / 100.0 * static_cast<double>(v.size() - 1);
    const auto lo = static_cast<size_t>(std::floor(pos));
    const size_t hi = std::min(lo + 1, v.size() - 1);
    const double f = pos - static_cast<double>(lo);
    return v[lo] + f * (v[hi] - v[lo]);
}
double median(const vecd& v) {
    return percentile(v, 50.0);
}
double mean(const vecd& v, int a = 0, int b = -1) {
    if (b < 0) {
        b = sz(v);
    }
    if (b <= a) {
        return 0.0;
    }
    double s = 0.0;
    for (int i = a; i < b; ++i) {
        s += v[static_cast<size_t>(i)];
    }
    return s / static_cast<double>(b - a);
}
double stddev(const vecd& v) {
    const double m = mean(v);
    double s = 0.0;
    for (double x : v) {
        s += (x - m) * (x - m);
    }
    return v.empty() ? 0.0 : std::sqrt(s / static_cast<double>(v.size()));
}
// interpolation lineaire de y (abscisses 0..n-1) ; hors bornes -> valeur au bord ou "right"
double interpIdx(const vecd& y, double x, double right = std::numeric_limits<double>::quiet_NaN()) {
    const int n = sz(y);
    if (n == 0) {
        return 0.0;
    }
    if (x <= 0.0) {
        return y[0];
    }
    if (x >= static_cast<double>(n - 1)) {
        return std::isnan(right) ? y[static_cast<size_t>(n - 1)] : right;
    }
    const auto i = static_cast<size_t>(x);
    const double f = x - static_cast<double>(i);
    return y[i] + f * (y[i + 1] - y[i]);
}
// interpolation sur abscisses quelconques (croissantes)
double interpXY(const vecd& xs, const vecd& ys, double x) {
    if (xs.empty()) {
        return 0.0;
    }
    if (x <= xs.front()) {
        return ys.front();
    }
    if (x >= xs.back()) {
        return ys.back();
    }
    const auto it = std::upper_bound(xs.begin(), xs.end(), x);
    const auto i = static_cast<size_t>(it - xs.begin());
    const double f = (x - xs[i - 1]) / (xs[i] - xs[i - 1]);
    return ys[i - 1] + f * (ys[i] - ys[i - 1]);
}
// index miroir (mode "reflect" de scipy : d c b a | a b c d)
inline int reflectIdx(int i, int n) {
    if (n <= 1) {
        return 0;
    }
    while (i < 0 || i >= n) {
        if (i < 0) {
            i = -i - 1;
        }
        if (i >= n) {
            i = 2 * n - i - 1;
        }
    }
    return i;
}
vecd uniformFilter(const vecd& v, int size) {
    const int n = sz(v);
    vecd out(v.size());
    const int left = size / 2;
    const int right = size - left - 1;
    // somme glissante avec bords en miroir
    double s = 0.0;
    for (int k = -left; k <= right; ++k) {
        s += v[static_cast<size_t>(reflectIdx(k, n))];
    }
    for (int i = 0; i < n; ++i) {
        out[static_cast<size_t>(i)] = s / static_cast<double>(size);
        s -= v[static_cast<size_t>(reflectIdx(i - left, n))];
        s += v[static_cast<size_t>(reflectIdx(i + right + 1, n))];
    }
    return out;
}
vecd maximumFilter(const vecd& v, int size) {
    const int n = sz(v);
    vecd out(v.size());
    const int left = size / 2;
    const int right = size - left - 1;
    for (int i = 0; i < n; ++i) {
        double m = -std::numeric_limits<double>::infinity();
        for (int k = i - left; k <= i + right; ++k) {
            m = std::max(m, v[static_cast<size_t>(reflectIdx(k, n))]);
        }
        out[static_cast<size_t>(i)] = m;
    }
    return out;
}
// ------------------------------------------------------------ FFT radix-2
void fft(std::vector<std::complex<double>>& a) {
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) {
            j ^= bit;
        }
        j ^= bit;
        if (i < j) {
            std::swap(a[i], a[j]);
        }
    }
    for (size_t len = 2; len <= n; len <<= 1) {
        const double ang = -2.0 * kPi / static_cast<double>(len);
        const std::complex<double> wl(std::cos(ang), std::sin(ang));
        for (size_t i = 0; i < n; i += len) {
            std::complex<double> w(1.0, 0.0);
            for (size_t j = 0; j < len / 2; ++j) {
                const auto u = a[i + j];
                const auto v = a[i + j + len / 2] * w;
                a[i + j] = u + v;
                a[i + j + len / 2] = u - v;
                w *= wl;
            }
        }
    }
}

struct Features {
    int frames = 0;
    std::vector<std::vector<float>> mag; // [frame][bin]
    mat logb;                            // [frame][band]
    vecd centres;
    vecd onset, lowOn, snareOn, rms, lowE;
    mat chroma; // [frame][12]
};

vecd flux(const mat& logb, const std::vector<bool>& useBand) {
    vecd f(logb.size(), 0.0);
    for (size_t t = 1; t < logb.size(); ++t) {
        double s = 0.0;
        for (size_t b = 0; b < logb[t].size(); ++b) {
            if (useBand[b]) {
                s += std::max(0.0, logb[t][b] - logb[t - 1][b]);
            }
        }
        f[t] = s;
    }
    return f;
}
vecd normalise(vecd v) {
    const vecd m = uniformFilter(v, static_cast<int>(kFps * 1.5));
    for (size_t i = 0; i < v.size(); ++i) {
        v[i] = std::max(0.0, v[i] - m[i]);
    }
    double s = percentile(v, 99.0);
    if (s == 0.0) {
        s = 1.0;
    }
    for (double& x : v) {
        x /= s;
    }
    return v;
}

Features computeFeatures(const std::vector<float>& x) {
    Features F;
    const int n = static_cast<int>(x.size());
    F.frames = n < kNfft ? 0 : 1 + (n - kNfft) / kHop;
    vecd win(kNfft);
    for (int i = 0; i < kNfft; ++i) {
        win[static_cast<size_t>(i)] = 0.5 - 0.5 * std::cos(2.0 * kPi * i / (kNfft - 1));
    }
    vecd freqs(kBins);
    for (int k = 0; k < kBins; ++k) {
        freqs[static_cast<size_t>(k)] = k * kAnalysisSampleRate / kNfft;
    }
    // bandes logarithmiques 30 Hz - 10 kHz
    vecd edges(kBands + 1);
    for (int i = 0; i <= kBands; ++i) {
        edges[static_cast<size_t>(i)] = 30.0 * std::pow(10000.0 / 30.0, static_cast<double>(i) / kBands);
    }
    std::vector<veci> bandBins(kBands);
    for (int b = 0; b < kBands; ++b) {
        for (int k = 0; k < kBins; ++k) {
            if (freqs[static_cast<size_t>(k)] >= edges[static_cast<size_t>(b)] &&
                    freqs[static_cast<size_t>(k)] < edges[static_cast<size_t>(b + 1)]) {
                bandBins[static_cast<size_t>(b)].push_back(k);
            }
        }
        if (bandBins[static_cast<size_t>(b)].empty()) {
            const double mid = (edges[static_cast<size_t>(b)] + edges[static_cast<size_t>(b + 1)]) / 2;
            bandBins[static_cast<size_t>(b)].push_back(iround(mid * kNfft / kAnalysisSampleRate));
        }
    }
    F.centres.resize(kBands);
    for (int b = 0; b < kBands; ++b) {
        F.centres[static_cast<size_t>(b)] = std::sqrt(edges[static_cast<size_t>(b)] * edges[static_cast<size_t>(b + 1)]);
    }
    // classes de hauteur pour le chroma (80 Hz - 4 kHz)
    veci pc(kBins, -1);
    for (int k = 1; k < kBins; ++k) {
        const double f = freqs[static_cast<size_t>(k)];
        if (f > 80.0 && f < 4000.0) {
            pc[static_cast<size_t>(k)] = ((iround(12.0 * std::log2(f / 440.0)) % 12) + 12) % 12;
        }
    }
    F.mag.assign(static_cast<size_t>(F.frames), std::vector<float>(kBins));
    F.logb.assign(static_cast<size_t>(F.frames), vecd(kBands));
    F.chroma.assign(static_cast<size_t>(F.frames), vecd(12, 0.0));
    F.rms.assign(static_cast<size_t>(F.frames), 0.0);
    std::vector<std::complex<double>> buf(kNfft);
    for (int t = 0; t < F.frames; ++t) {
        const size_t off = static_cast<size_t>(t) * kHop;
        for (int i = 0; i < kNfft; ++i) {
            buf[static_cast<size_t>(i)] = std::complex<double>(x[off + static_cast<size_t>(i)] * win[static_cast<size_t>(i)], 0.0);
        }
        fft(buf);
        auto& m = F.mag[static_cast<size_t>(t)];
        double s2 = 0.0;
        for (int k = 0; k < kBins; ++k) {
            const double a = std::abs(buf[static_cast<size_t>(k)]);
            m[static_cast<size_t>(k)] = static_cast<float>(a);
            s2 += a * a;
            const int c = pc[static_cast<size_t>(k)];
            if (c >= 0) {
                F.chroma[static_cast<size_t>(t)][static_cast<size_t>(c)] += a * a;
            }
        }
        F.rms[static_cast<size_t>(t)] = std::sqrt(s2 / kBins);
        for (int b = 0; b < kBands; ++b) {
            double s = 0.0;
            for (int k : bandBins[static_cast<size_t>(b)]) {
                s += m[static_cast<size_t>(k)];
            }
            F.logb[static_cast<size_t>(t)][static_cast<size_t>(b)] = std::log1p(100.0 * s);
        }
    }
    std::vector<bool> all(kBands, true), low(kBands), snare(kBands);
    for (int b = 0; b < kBands; ++b) {
        const double c = F.centres[static_cast<size_t>(b)];
        low[static_cast<size_t>(b)] = c < 130.0;
        snare[static_cast<size_t>(b)] = c > 1500.0 && c < 6000.0;
    }
    F.onset = normalise(flux(F.logb, all));
    F.lowOn = normalise(flux(F.logb, low));
    F.snareOn = normalise(flux(F.logb, snare));
    F.lowE.assign(static_cast<size_t>(F.frames), 0.0);
    for (int t = 0; t < F.frames; ++t) {
        double s = 0.0;
        for (int b = 0; b < kBands; ++b) {
            if (low[static_cast<size_t>(b)]) {
                const double e = std::expm1(F.logb[static_cast<size_t>(t)][static_cast<size_t>(b)]) / 100.0;
                s += e * e;
            }
        }
        F.lowE[static_cast<size_t>(t)] = std::sqrt(s);
    }
    return F;
}

// ------------------------------------------------------------ tempo local
void tempoLocal(const vecd& onset, vecd* pCentres, vecd* pBpm) {
    const int W = static_cast<int>(8.0 * kFps);
    const int H = static_cast<int>(0.5 * kFps);
    vecd bpms;
    for (double b = 60.0; b <= 200.0001; b += 0.25) {
        bpms.push_back(b);
    }
    const int K = sz(bpms);
    vecd lags(bpms.size());
    for (int k = 0; k < K; ++k) {
        lags[static_cast<size_t>(k)] = 60.0 * kFps / bpms[static_cast<size_t>(k)];
    }
    const int maxLag = static_cast<int>(lags[0] * 4.0) + 2;
    mat S;
    vecd centres;
    const int n = sz(onset);
    for (int a = 0; a < std::max(1, n - W); a += H) {
        const int len = std::min(W, n - a);
        if (len <= 0) {
            break;
        }
        vecd seg(onset.begin() + a, onset.begin() + a + len);
        const double m = mean(seg);
        for (double& v : seg) {
            v -= m;
        }
        const int L = std::min(maxLag, len);
        vecd ac(static_cast<size_t>(L), 0.0);
        for (int lag = 0; lag < L; ++lag) {
            double s = 0.0;
            for (int i = 0; i + lag < len; ++i) {
                s += seg[static_cast<size_t>(i)] * seg[static_cast<size_t>(i + lag)];
            }
            ac[static_cast<size_t>(lag)] = s;
        }
        const double a0 = ac[0] + 1e-9;
        for (double& v : ac) {
            v /= a0;
        }
        vecd row(bpms.size());
        double mx = 0.0;
        for (int k = 0; k < K; ++k) {
            const double lg = lags[static_cast<size_t>(k)];
            const double s1 = interpIdx(ac, lg);
            const double s2 = interpIdx(ac, lg * 2.0, 0.0);
            const double s4 = interpIdx(ac, lg * 4.0, 0.0);
            const double bp = bpms[static_cast<size_t>(k)];
            const double prior = std::exp(-0.5 * std::pow(std::log2(bp / 112.0) / 0.55, 2.0));
            const double v = std::max(0.0, s1 + 0.6 * s2 + 0.5 * s4) * prior;
            row[static_cast<size_t>(k)] = v;
            mx = std::max(mx, v);
        }
        for (double& v : row) {
            v = std::log(v / (mx + 1e-9) + 1e-3);
        }
        S.push_back(row);
        centres.push_back((a + W / 2.0) / kFps);
    }
    const int N = static_cast<int>(S.size());
    if (N == 0) {
        *pCentres = {0.0};
        *pBpm = {120.0};
        return;
    }
    // transitions : rester proche ; un vrai changement de tempo coute cher mais reste possible
    mat trans(bpms.size(), vecd(bpms.size()));
    for (int i = 0; i < K; ++i) {
        for (int j = 0; j < K; ++j) {
            const double d = std::abs(std::log2(bpms[static_cast<size_t>(i)] / bpms[static_cast<size_t>(j)]));
            trans[static_cast<size_t>(i)][static_cast<size_t>(j)] = d > 0.03 ? -14.0 : -60.0 * d * d;
        }
    }
    vecd score = S[0];
    std::vector<veci> back(static_cast<size_t>(N), veci(static_cast<size_t>(K), 0));
    for (int t = 1; t < N; ++t) {
        vecd ns(bpms.size());
        for (int i = 0; i < K; ++i) {
            double best = -1e300;
            int bj = 0;
            const vecd& tr = trans[static_cast<size_t>(i)];
            for (int j = 0; j < K; ++j) {
                const double v = score[static_cast<size_t>(j)] + tr[static_cast<size_t>(j)];
                if (v > best) {
                    best = v;
                    bj = j;
                }
            }
            back[static_cast<size_t>(t)][static_cast<size_t>(i)] = bj;
            ns[static_cast<size_t>(i)] = best + S[static_cast<size_t>(t)][static_cast<size_t>(i)];
        }
        score = ns;
    }
    veci path(static_cast<size_t>(N));
    path[static_cast<size_t>(N - 1)] = static_cast<int>(std::max_element(score.begin(), score.end()) - score.begin());
    for (int t = N - 1; t > 0; --t) {
        path[static_cast<size_t>(t - 1)] = back[static_cast<size_t>(t)][static_cast<size_t>(path[static_cast<size_t>(t)])];
    }
    pBpm->resize(static_cast<size_t>(N));
    for (int t = 0; t < N; ++t) {
        (*pBpm)[static_cast<size_t>(t)] = bpms[static_cast<size_t>(path[static_cast<size_t>(t)])];
    }
    *pCentres = centres;
}

// ------------------------------------------------------------ grille
struct Seg {
    double t0, t1, bpm;
};

std::vector<Seg> segmentsTempo(const vecd& tt, const vecd& bb, double duree) {
    struct Run {
        double t0, t1;
        vecd v;
    };
    std::vector<Run> runs;
    for (size_t i = 0; i < tt.size(); ++i) {
        if (!runs.empty() && std::abs(std::log2(bb[i] / median(runs.back().v))) < 0.025) {
            runs.back().v.push_back(bb[i]);
            runs.back().t1 = tt[i];
        } else {
            runs.push_back({tt[i], tt[i], {bb[i]}});
        }
    }
    bool changed = true;
    while (changed && runs.size() > 1) {
        changed = false;
        for (size_t i = 0; i < runs.size(); ++i) {
            if (runs[i].t1 - runs[i].t0 < 8.0) {
                size_t j;
                if (i > 0 && (i == runs.size() - 1 || runs[i - 1].v.size() >= runs[i + 1].v.size())) {
                    j = i - 1;
                } else {
                    j = i + 1;
                }
                const double m = median(runs[j].v);
                runs[j].v.insert(runs[j].v.end(), runs[i].v.size(), m);
                runs[j].t0 = std::min(runs[j].t0, runs[i].t0);
                runs[j].t1 = std::max(runs[j].t1, runs[i].t1);
                runs.erase(runs.begin() + static_cast<long>(i));
                changed = true;
                break;
            }
        }
    }
    std::vector<Seg> segs;
    for (size_t i = 0; i < runs.size(); ++i) {
        const double t0 = i == 0 ? 0.0 : (runs[i - 1].t1 + runs[i].t0) / 2;
        const double t1 = i == runs.size() - 1 ? duree : (runs[i].t1 + runs[i + 1].t0) / 2;
        segs.push_back({t0, t1, median(runs[i].v)});
    }
    return segs;
}

struct GridFit {
    vecd beats; // en trames
    double bpm = 0.0;
    double residueMs = 0.0;
};

GridFit fitGrid(const vecd& env, const vecd& kick, double t0, double t1, double bpm) {
    const double a = static_cast<int>(t0 * kFps);
    const double b = static_cast<int>(t1 * kFps);
    const double p0 = 60.0 * kFps / bpm;
    double bestV = -1.0, bestP = p0, bestPh = 0.0;
    const double limit = static_cast<double>(sz(env) - 1);
    for (int ip = 0; ip < 61; ++ip) {
        const double p = p0 * 0.985 + (p0 * 1.015 - p0 * 0.985) * ip / 60.0;
        const int nk = static_cast<int>((b - a) / p) + 1;
        for (double ph = 0.0; ph < p; ph += 0.5) {
            double v = 0.0;
            for (int k = 0; k < nk; ++k) {
                const double pos = a + ph + k * p;
                if (pos < limit) {
                    v += interpIdx(env, pos);
                }
            }
            if (v > bestV) {
                bestV = v;
                bestP = p;
                bestPh = ph;
            }
        }
    }
    const double p = bestP;
    double ph = bestPh;
    const int nk = static_cast<int>((b - a) / p) + 1;
    double on = 0.0, off = 0.0;
    for (int k = 0; k < nk; ++k) {
        on += interpIdx(kick, a + ph + k * p);
        off += interpIdx(kick, a + ph + p / 2 + k * p);
    }
    if (off > 1.3 * on) {
        ph += p / 2;
    }
    double first = a + ph;
    while (first - p > -0.06 * kFps) {
        first -= p;
    }
    GridFit g;
    const int nb = static_cast<int>((b - first) / p) + 1;
    for (int k = 0; k < nb; ++k) {
        g.beats.push_back(std::max(0.0, first + k * p));
    }
    g.bpm = 60.0 * kFps / p;
    const int r = static_cast<int>(0.06 * kFps);
    vecd res;
    for (double x : g.beats) {
        const int xi = static_cast<int>(x);
        const int lo = std::max(0, xi - r);
        const int hi = std::min(sz(env) - 1, xi + r);
        if (hi < lo) {
            continue;
        }
        int am = lo;
        for (int i = lo; i <= hi; ++i) {
            if (env[static_cast<size_t>(i)] > env[static_cast<size_t>(am)]) {
                am = i;
            }
        }
        if (env[static_cast<size_t>(am)] > 0.3) {
            res.push_back(std::abs(am - x));
        }
    }
    g.residueMs = res.empty() ? 0.0 : median(res) / kFps * 1000.0;
    return g;
}

double scoreGrid(const vecd& env, const vecd& beats) {
    if (beats.empty()) {
        return 0.0;
    }
    double s = 0.0;
    for (double x : beats) {
        s += interpIdx(env, x);
    }
    return s / static_cast<double>(beats.size());
}

vecd buildGrid(const vecd& env, const vecd& kick, const vecd& tt, const vecd& bb, double duree,
        std::vector<TempoSegment>* pInfo) {
    std::vector<Seg> segs = segmentsTempo(tt, bb, duree);
    // 1) fausse transition : le segment colle aussi bien au tempo du voisin
    bool changed = true;
    while (changed && segs.size() > 1) {
        changed = false;
        for (size_t i = 0; i < segs.size() && !changed; ++i) {
            const double own = scoreGrid(env, fitGrid(env, kick, segs[i].t0, segs[i].t1, segs[i].bpm).beats);
            for (int dj : {-1, 1}) {
                const long jl = static_cast<long>(i) + dj;
                if (jl < 0 || jl >= static_cast<long>(segs.size())) {
                    continue;
                }
                const auto j = static_cast<size_t>(jl);
                const double alt = scoreGrid(env, fitGrid(env, kick, segs[i].t0, segs[i].t1, segs[j].bpm).beats);
                const bool same = std::abs(std::log2(segs[i].bpm / segs[j].bpm)) < 0.006;
                if (alt >= 0.9 * own || same) {
                    const size_t lo = std::min(i, j), hi = std::max(i, j);
                    if (same) {
                        const vecd whole = fitGrid(env, kick, segs[lo].t0, segs[hi].t1, segs[j].bpm).beats;
                        vecd sep = fitGrid(env, kick, segs[lo].t0, segs[lo].t1, segs[lo].bpm).beats;
                        const vecd s2 = fitGrid(env, kick, segs[hi].t0, segs[hi].t1, segs[hi].bpm).beats;
                        sep.insert(sep.end(), s2.begin(), s2.end());
                        if (scoreGrid(env, whole) < 0.97 * scoreGrid(env, sep)) {
                            continue;
                        }
                    }
                    const double nb = segs[j].bpm;
                    segs[lo] = {segs[lo].t0, segs[hi].t1, nb};
                    segs.erase(segs.begin() + static_cast<long>(hi));
                    changed = true;
                    break;
                }
            }
        }
    }
    // 2) segment coince entre deux voisins au meme tempo
    size_t i = 1;
    while (segs.size() >= 3 && i < segs.size() - 1) {
        const double a = segs[i - 1].bpm, b = segs[i + 1].bpm;
        if (std::abs(std::log2(a / b)) < 0.01 && std::abs(std::log2(segs[i].bpm / a)) > 0.01) {
            segs[i - 1] = {segs[i - 1].t0, segs[i + 1].t1, a};
            segs.erase(segs.begin() + static_cast<long>(i), segs.begin() + static_cast<long>(i + 2));
            i = std::max<size_t>(1, i - 1);
        } else {
            ++i;
        }
    }
    // 3) confusions 4/3, 3/2 (triolets, dembow, half-time)
    for (auto& sg : segs) {
        double own = scoreGrid(env, fitGrid(env, kick, sg.t0, sg.t1, sg.bpm).beats);
        for (double r : {0.75, 4.0 / 3.0, 2.0 / 3.0, 1.5}) {
            const double alt = scoreGrid(env, fitGrid(env, kick, sg.t0, sg.t1, sg.bpm * r).beats);
            if (alt > 1.2 * own && sg.bpm * r >= 60.0 && sg.bpm * r <= 190.0) {
                sg.bpm *= r;
                own = alt;
            }
        }
    }
    vecd allb;
    for (const auto& sg : segs) {
        GridFit g = fitGrid(env, kick, sg.t0, sg.t1, sg.bpm);
        // les edits DJ sont presque toujours a BPM entier
        const double ent = std::round(g.bpm);
        if (std::abs(ent - g.bpm) < 0.6 && std::abs(ent - g.bpm) > 1e-3) {
            GridFit g2 = fitGrid(env, kick, sg.t0, sg.t1, ent);
            if (!g2.beats.empty()) {
                const double p = 60.0 * kFps / ent;
                const double first = g2.beats[0];
                for (size_t k = 0; k < g2.beats.size(); ++k) {
                    g2.beats[k] = first + static_cast<double>(k) * p;
                }
                if (scoreGrid(env, g2.beats) >= 0.985 * scoreGrid(env, g.beats)) {
                    g = g2;
                    g.bpm = ent;
                }
            }
        }
        vecd bts;
        for (double x : g.beats) {
            if (allb.empty() || x > allb.back() + 0.6 * (60.0 * kFps / g.bpm)) {
                bts.push_back(x);
            }
        }
        TempoSegment ts;
        ts.startSec = bts.empty() ? sg.t0 : bts[0] / kFps;
        ts.bpm = std::round(g.bpm * 100.0) / 100.0;
        ts.beats = sz(bts);
        ts.residueMs = g.residueMs;
        pInfo->push_back(ts);
        allb.insert(allb.end(), bts.begin(), bts.end());
    }
    vecd out;
    for (double x : allb) {
        if (x < static_cast<double>(sz(env) - 2)) {
            out.push_back(x);
        }
    }
    return out;
}

// tempo joue a la main : suivi temps par temps (Ellis)
vecd followBeats(const vecd& onset, const vecd& tt, const vecd& bb) {
    const int n = sz(onset);
    vecd per(static_cast<size_t>(n));
    for (int t = 0; t < n; ++t) {
        per[static_cast<size_t>(t)] = 60.0 * kFps / interpXY(tt, bb, t / kFps);
    }
    vecd score(onset);
    veci back(static_cast<size_t>(n), -1);
    for (int t = 0; t < n; ++t) {
        const double p = per[static_cast<size_t>(t)];
        int a = static_cast<int>(t - 1.5 * p);
        const int b = static_cast<int>(t - 0.66 * p);
        if (b <= 0) {
            continue;
        }
        a = std::max(a, 0);
        double best = -1e300;
        int bj = -1;
        for (int pr = a; pr < b; ++pr) {
            const double l = std::log((t - pr) / p);
            const double c = score[static_cast<size_t>(pr)] - 180.0 * l * l;
            if (c > best) {
                best = c;
                bj = pr;
            }
        }
        if (bj >= 0 && best > 0) {
            score[static_cast<size_t>(t)] = onset[static_cast<size_t>(t)] + best;
            back[static_cast<size_t>(t)] = bj;
        }
    }
    const int tail = std::max(1, static_cast<int>(per.back()));
    int t = n - tail;
    for (int k = n - tail; k < n; ++k) {
        if (score[static_cast<size_t>(k)] > score[static_cast<size_t>(t)]) {
            t = k;
        }
    }
    veci bs{t};
    while (back[static_cast<size_t>(t)] >= 0) {
        t = back[static_cast<size_t>(t)];
        bs.push_back(t);
    }
    std::reverse(bs.begin(), bs.end());
    // recalage parabolique sur l'attaque la plus proche
    const int r = static_cast<int>(0.025 * kFps);
    vecd out;
    for (int b : bs) {
        const int a = std::max(1, b - r), c = std::min(n - 2, b + r);
        int j = a;
        for (int k = a; k <= c; ++k) {
            if (onset[static_cast<size_t>(k)] > onset[static_cast<size_t>(j)]) {
                j = k;
            }
        }
        const double y0 = onset[static_cast<size_t>(j - 1)], y1 = onset[static_cast<size_t>(j)], y2 = onset[static_cast<size_t>(j + 1)];
        const double den = y0 - 2 * y1 + y2;
        const double off = den < 0 ? 0.5 * (y0 - y2) / den : 0.0;
        out.push_back(y1 > 0.15 ? j + off : static_cast<double>(b));
    }
    return out;
}

// ------------------------------------------------------------ temps forts
struct Downbeats {
    veci state;
    vecd d;
    veci events;
};

Downbeats findDownbeats(const vecd& beats, const Features& F, int debut) {
    const int nb = sz(beats);
    Downbeats R;
    R.state.assign(static_cast<size_t>(nb), 0);
    R.d.assign(static_cast<size_t>(nb), 0.0);
    if (nb < 8) {
        for (int i = 0; i < nb; ++i) {
            R.state[static_cast<size_t>(i)] = i % 4;
        }
        return R;
    }
    veci bi(static_cast<size_t>(nb));
    for (int i = 0; i < nb; ++i) {
        bi[static_cast<size_t>(i)] = iround(beats[static_cast<size_t>(i)]);
    }
    const int nf = F.frames;
    mat chromaB(static_cast<size_t>(nb), vecd(12, 0.0)), bandsB(static_cast<size_t>(nb), vecd(kBands, 0.0));
    for (int i = 0; i < nb; ++i) {
        const int s0 = std::min(bi[static_cast<size_t>(i)], nf - 1);
        const int s1 = i + 1 < nb ? std::min(bi[static_cast<size_t>(i + 1)], nf - 1) : nf - 1;
        const int e = std::max(s0 + 1, s1);
        double tot = 0.0;
        for (int t = s0; t < e && t < nf; ++t) {
            for (int c = 0; c < 12; ++c) {
                chromaB[static_cast<size_t>(i)][static_cast<size_t>(c)] += F.chroma[static_cast<size_t>(t)][static_cast<size_t>(c)];
            }
            for (int b = 0; b < kBands; ++b) {
                bandsB[static_cast<size_t>(i)][static_cast<size_t>(b)] += F.logb[static_cast<size_t>(t)][static_cast<size_t>(b)];
            }
        }
        const double cnt = std::max(1, std::min(e, nf) - s0);
        for (int c = 0; c < 12; ++c) {
            chromaB[static_cast<size_t>(i)][static_cast<size_t>(c)] /= cnt;
            tot += chromaB[static_cast<size_t>(i)][static_cast<size_t>(c)];
        }
        for (int c = 0; c < 12; ++c) {
            chromaB[static_cast<size_t>(i)][static_cast<size_t>(c)] /= tot + 1e-9;
        }
        for (int b = 0; b < kBands; ++b) {
            bandsB[static_cast<size_t>(i)][static_cast<size_t>(b)] /= cnt;
        }
    }
    const int r = static_cast<int>(0.03 * kFps);
    auto winMax = [&](const vecd& v, int b) {
        double m = 0.0;
        for (int k = std::max(0, b - r); k <= std::min(sz(v) - 1, b + r); ++k) {
            m = std::max(m, v[static_cast<size_t>(k)]);
        }
        return m;
    };
    vecd kick(static_cast<size_t>(nb)), snare(static_cast<size_t>(nb)), harm(static_cast<size_t>(nb), 0.0), nouv(static_cast<size_t>(nb), 0.0);
    for (int i = 0; i < nb; ++i) {
        kick[static_cast<size_t>(i)] = winMax(F.lowOn, bi[static_cast<size_t>(i)]);
        snare[static_cast<size_t>(i)] = winMax(F.snareOn, bi[static_cast<size_t>(i)]);
    }
    for (int i = 2; i < nb - 2; ++i) {
        double h = 0.0;
        for (int c = 0; c < 12; ++c) {
            const double after = (chromaB[static_cast<size_t>(i)][static_cast<size_t>(c)] + chromaB[static_cast<size_t>(i + 1)][static_cast<size_t>(c)]) / 2;
            const double before = (chromaB[static_cast<size_t>(i - 2)][static_cast<size_t>(c)] + chromaB[static_cast<size_t>(i - 1)][static_cast<size_t>(c)]) / 2;
            h += std::abs(after - before);
        }
        harm[static_cast<size_t>(i)] = h;
        double s = 0.0;
        for (int b = 0; b < kBands; ++b) {
            const double after = (bandsB[static_cast<size_t>(i)][static_cast<size_t>(b)] + bandsB[static_cast<size_t>(i + 1)][static_cast<size_t>(b)]) / 2;
            const double before = (bandsB[static_cast<size_t>(i - 2)][static_cast<size_t>(b)] + bandsB[static_cast<size_t>(i - 1)][static_cast<size_t>(b)]) / 2;
            s += (after - before) * (after - before);
        }
        nouv[static_cast<size_t>(i)] = std::sqrt(s);
    }
    auto z = [](const vecd& v) {
        const double m = median(v), s = stddev(v) + 1e-9;
        vecd o(v.size());
        for (size_t i = 0; i < v.size(); ++i) {
            o[i] = (v[i] - m) / s;
        }
        return o;
    };
    const vecd zh = z(harm), zk = z(kick), zn = z(nouv), zs = z(snare);
    vecd& d = R.d;
    for (int i = 0; i < nb; ++i) {
        const auto u = static_cast<size_t>(i);
        d[u] = std::clamp(1.0 * zh[u] + 0.7 * zk[u] + 0.8 * zn[u] - 0.5 * zs[u], -2.5, 4.0);
    }
    // retour franc de la basse : un « 1 » presque a coup sur
    vecd lowb(static_cast<size_t>(nb));
    for (int i = 0; i < nb; ++i) {
        const int a = std::max(0, bi[static_cast<size_t>(i)] - 2);
        const int b = std::min(nf, bi[static_cast<size_t>(i)] + static_cast<int>(0.25 * kFps));
        lowb[static_cast<size_t>(i)] = mean(F.lowE, a, b);
    }
    const double lmax = *std::max_element(lowb.begin(), lowb.end());
    for (int i = 2; i < nb - 2; ++i) {
        const double avant = (lowb[static_cast<size_t>(i - 2)] + lowb[static_cast<size_t>(i - 1)]) / 2;
        const double apres = (lowb[static_cast<size_t>(i)] + lowb[static_cast<size_t>(i + 1)]) / 2;
        // la basse doit RESTER 4 temps : un coup isole sur le 4e temps n'est pas un retour
        double tient = 1e300;
        for (int k = i; k < std::min(nb, i + 4); ++k) {
            tient = std::min(tient, lowb[static_cast<size_t>(k)]);
        }
        if (apres > 6.0 * (avant + 1e-6) && apres > 0.25 * lmax && tient > 3.0 * (avant + 1e-6)) {
            d[static_cast<size_t>(i)] += 6.0;
            R.events.push_back(i);
        }
    }
    // Viterbi sur la position dans la mesure ; le premier temps audible est un « 1 »
    constexpr int S = 4;
    constexpr double kIrr = 12.0;
    const bool introFixe = !R.events.empty() && (R.events.front() - debut) % S == 0;
    double score[S] = {0.0, -1e9, -1e9, -1e9};
    std::vector<std::array<int, S>> back(static_cast<size_t>(nb));
    for (int i = debut + 1; i < nb; ++i) {
        double ns[S];
        for (int s = 0; s < S; ++s) {
            double best = -1e300;
            int bj = 0;
            for (int p = 0; p < S; ++p) {
                const double tr = ((p + 1) % S == s) ? 0.0 : -kIrr;
                if (score[p] + tr > best) {
                    best = score[p] + tr;
                    bj = p;
                }
            }
            back[static_cast<size_t>(i)][static_cast<size_t>(s)] = bj;
            double em = (s == 0 ? d[static_cast<size_t>(i)] : -0.33 * d[static_cast<size_t>(i)]);
            // intro reguliere entre le premier temps audible et le premier retour de la basse
            if (introFixe && i <= R.events.front() && s != (i - debut) % S) {
                em = -1e6;
            }
            ns[s] = best + em;
        }
        for (int s = 0; s < S; ++s) {
            score[s] = ns[s];
        }
    }
    int cur = 0;
    for (int s = 1; s < S; ++s) {
        if (score[s] > score[cur]) {
            cur = s;
        }
    }
    R.state[static_cast<size_t>(nb - 1)] = cur;
    for (int i = nb - 1; i > debut; --i) {
        R.state[static_cast<size_t>(i - 1)] = back[static_cast<size_t>(i)][static_cast<size_t>(R.state[static_cast<size_t>(i)])];
    }
    for (int i = debut - 1; i >= 0; --i) {
        R.state[static_cast<size_t>(i)] = (R.state[static_cast<size_t>(i + 1)] + S - 1) % S;
    }
    return R;
}

// ------------------------------------------------------------ sections
double priorPosition(int j, const veci& anchors) {
    int a = 0;
    for (int x : anchors) {
        if (x <= j) {
            a = std::max(a, x);
        }
    }
    const int k = j - a;
    if (k % 8 == 0) {
        return 0.25;
    }
    if (k % 4 == 0) {
        return -0.1;
    }
    if (k % 2 == 0) {
        return -0.8;
    }
    return -1.3;
}

std::pair<double, veci> segmentFrom(const vecd& nov, int nbar, double lam, const veci& anchors, int a0) {
    vecd best(static_cast<size_t>(nbar + 1), -1e9);
    veci back(static_cast<size_t>(nbar + 1), 0);
    best[0] = 0.0;
    if (a0 > 0) {
        best[static_cast<size_t>(a0)] = nov[static_cast<size_t>(a0)] - lam - 0.3;
    }
    veci anc{a0};
    for (int x : anchors) {
        if (x > a0) {
            anc.push_back(x);
        }
    }
    for (int j = a0 + 1; j <= nbar; ++j) {
        const double pj = j < nbar ? priorPosition(j, anc) : 0.0;
        const double nj = j < nbar ? nov[static_cast<size_t>(j)] : 0.0;
        for (int i = std::max(a0, j - 40); i < j - 1; ++i) {
            const double g = best[static_cast<size_t>(i)] - lam + nj + pj;
            if (g > best[static_cast<size_t>(j)]) {
                best[static_cast<size_t>(j)] = g;
                back[static_cast<size_t>(j)] = i;
            }
        }
    }
    veci b{nbar};
    while (b.back() > 0) {
        b.push_back(back[static_cast<size_t>(b.back())]);
    }
    std::reverse(b.begin(), b.end());
    return {best[static_cast<size_t>(nbar)], b};
}

struct SectionsRaw {
    veci bounds;
    vecd kickp, loud;
    std::set<int> strong;
};

SectionsRaw sectionsRaw(const vecd& bars, const Features& F, veci anchors, std::set<int> strong) {
    const int nbar = sz(bars) - 1;
    SectionsRaw R;
    mat feats;
    for (int i = 0; i < nbar; ++i) {
        const int a = static_cast<int>(bars[static_cast<size_t>(i)]);
        const int b = std::max(a + 1, static_cast<int>(bars[static_cast<size_t>(i + 1)]));
        vecd f(kBands + 12, 0.0);
        vecd ch(12, 0.0);
        vecd le;
        double ld = 0.0;
        int cnt = 0;
        for (int t = a; t < b && t < F.frames; ++t, ++cnt) {
            for (int k = 0; k < kBands; ++k) {
                f[static_cast<size_t>(k)] += F.logb[static_cast<size_t>(t)][static_cast<size_t>(k)];
            }
            for (int c = 0; c < 12; ++c) {
                ch[static_cast<size_t>(c)] += F.chroma[static_cast<size_t>(t)][static_cast<size_t>(c)];
            }
            le.push_back(F.lowE[static_cast<size_t>(t)]);
            ld += F.rms[static_cast<size_t>(t)];
        }
        cnt = std::max(cnt, 1);
        double cs = 0.0;
        for (int c = 0; c < 12; ++c) {
            ch[static_cast<size_t>(c)] /= cnt;
            cs += ch[static_cast<size_t>(c)];
        }
        for (int k = 0; k < kBands; ++k) {
            f[static_cast<size_t>(k)] /= cnt;
        }
        for (int c = 0; c < 12; ++c) {
            f[static_cast<size_t>(kBands + c)] = 0.5 * ch[static_cast<size_t>(c)] / (cs + 1e-9) * 12;
        }
        feats.push_back(f);
        R.kickp.push_back(percentile(le, 90.0));
        R.loud.push_back(ld / cnt);
    }
    // normalisation des descripteurs
    const size_t nd = kBands + 12;
    for (size_t k = 0; k < nd; ++k) {
        double m = 0.0, s = 0.0;
        for (auto& f : feats) {
            m += f[k];
        }
        m /= std::max(1, nbar);
        for (auto& f : feats) {
            s += (f[k] - m) * (f[k] - m);
        }
        s = std::sqrt(s / std::max(1, nbar)) + 1e-6;
        for (auto& f : feats) {
            f[k] = (f[k] - m) / s;
        }
    }
    mat D(static_cast<size_t>(nbar), vecd(static_cast<size_t>(nbar), 0.0));
    vecd alld;
    for (int i = 0; i < nbar; ++i) {
        for (int j = 0; j < nbar; ++j) {
            double s = 0.0;
            for (size_t k = 0; k < nd; ++k) {
                const double e = feats[static_cast<size_t>(i)][k] - feats[static_cast<size_t>(j)][k];
                s += e * e;
            }
            D[static_cast<size_t>(i)][static_cast<size_t>(j)] = std::sqrt(s);
            alld.push_back(D[static_cast<size_t>(i)][static_cast<size_t>(j)]);
        }
    }
    const double md = median(alld) + 1e-9;
    vecd nov(static_cast<size_t>(nbar), 0.0);
    for (int L : {4, 8}) {
        vecd w(static_cast<size_t>(2 * L));
        for (int n = 0; n < 2 * L; ++n) {
            const double x = (n - (2 * L - 1) / 2.0) / (L / 1.5);
            w[static_cast<size_t>(n)] = std::exp(-0.5 * x * x);
        }
        vecd v(static_cast<size_t>(nbar));
        double vmax = 0.0;
        for (int i = 0; i < nbar; ++i) {
            double s = 0.0;
            for (int u = 0; u < 2 * L; ++u) {
                for (int q = 0; q < 2 * L; ++q) {
                    const int ii = std::clamp(i - L + u, 0, nbar - 1);
                    const int jj = std::clamp(i - L + q, 0, nbar - 1);
                    const double sim = std::exp(-D[static_cast<size_t>(ii)][static_cast<size_t>(jj)] / md);
                    const double sg = ((u < L) == (q < L)) ? 1.0 : -1.0;
                    s += sim * sg * w[static_cast<size_t>(u)] * w[static_cast<size_t>(q)];
                }
            }
            v[static_cast<size_t>(i)] = s;
            vmax = std::max(vmax, s);
        }
        for (int i = 0; i < nbar; ++i) {
            nov[static_cast<size_t>(i)] += v[static_cast<size_t>(i)] / (vmax + 1e-9);
        }
    }
    vecd de(static_cast<size_t>(nbar), 0.0), dk(static_cast<size_t>(nbar), 0.0);
    const double kmax = *std::max_element(R.kickp.begin(), R.kickp.end()) + 1e-9;
    for (int i = 1; i < nbar; ++i) {
        de[static_cast<size_t>(i)] = std::abs(std::log(R.loud[static_cast<size_t>(i)] + 1e-9) - std::log(R.loud[static_cast<size_t>(i - 1)] + 1e-9));
        dk[static_cast<size_t>(i)] = std::abs(R.kickp[static_cast<size_t>(i)] - R.kickp[static_cast<size_t>(i - 1)]) / kmax;
    }
    const double demax = *std::max_element(de.begin(), de.end()) + 1e-9;
    for (int i = 0; i < nbar; ++i) {
        const auto u = static_cast<size_t>(i);
        nov[u] = nov[u] / 2 + 0.6 * de[u] / demax + 0.6 * dk[u];
    }
    const double p98 = percentile(nov, 98.0) + 1e-9;
    for (double& x : nov) {
        x /= p98;
    }
    {
        // fill dans la derniere mesure : la mesure suivante en profite
        vecd prev = nov;
        for (int i = 1; i < nbar; ++i) {
            nov[static_cast<size_t>(i)] = std::max(nov[static_cast<size_t>(i)], 0.9 * prev[static_cast<size_t>(i - 1)]);
        }
    }
    const double kref = 0.45 * (percentile(R.kickp, 85.0) + 1e-9);
    std::vector<bool> kon(static_cast<size_t>(nbar));
    for (int i = 0; i < nbar; ++i) {
        kon[static_cast<size_t>(i)] = R.kickp[static_cast<size_t>(i)] > kref;
    }
    veci entrees;
    for (int i = 1; i < nbar - 1; ++i) {
        bool avAll = true, avAny = false;
        int avN = 0;
        for (int k = std::max(0, i - 2); k < i; ++k, ++avN) {
            avAll = avAll && kon[static_cast<size_t>(k)];
            avAny = avAny || kon[static_cast<size_t>(k)];
        }
        const bool apAll = kon[static_cast<size_t>(i)] && kon[static_cast<size_t>(i + 1)];
        const bool apAny = kon[static_cast<size_t>(i)] || kon[static_cast<size_t>(i + 1)];
        if ((apAll && !avAny) || (!apAny && avAll && avN == 2)) {
            nov[static_cast<size_t>(i)] += 1.0;
            if (apAll) {
                entrees.push_back(i);
            }
        }
    }
    for (int i = 1; i < nbar; ++i) {
        const double k0 = R.kickp[static_cast<size_t>(i - 1)], k1 = R.kickp[static_cast<size_t>(i)];
        if (k1 > 2.5 * k0 && k1 > 0.3 * kmax && (i + 1 >= nbar || R.kickp[static_cast<size_t>(i + 1)] > 0.6 * k1)) {
            strong.insert(i);
            anchors.push_back(i);
        }
    }
    for (int j : strong) {
        if (j < nbar) {
            nov[static_cast<size_t>(j)] += 3.0;
        }
    }
    std::sort(anchors.begin(), anchors.end());
    veci cand{0};
    for (int a : entrees) {
        if (a > 0 && a <= 4) {
            cand.push_back(a);
        }
    }
    double bestS = -1e300;
    for (int a0 : cand) {
        auto r = segmentFrom(nov, nbar, 0.35, anchors, a0);
        if (r.first > bestS) {
            bestS = r.first;
            R.bounds = r.second;
        }
    }
    R.strong = strong;
    return R;
}

std::vector<std::string> labelSections(const veci& bounds, const vecd& kickp, const vecd& loud, const std::set<int>& strong) {
    const int nseg = static_cast<int>(bounds.size()) - 1;
    vecd db(static_cast<size_t>(nseg)), k(static_cast<size_t>(nseg));
    for (int i = 0; i < nseg; ++i) {
        const int a = bounds[static_cast<size_t>(i)], b = bounds[static_cast<size_t>(i + 1)];
        db[static_cast<size_t>(i)] = 20.0 * std::log10(mean(loud, a, b) + 1e-9);
        k[static_cast<size_t>(i)] = median(vecd(kickp.begin() + a, kickp.begin() + b));
    }
    const double kref = percentile(kickp, 85.0) + 1e-9;
    std::vector<bool> kick(static_cast<size_t>(nseg));
    for (int i = 0; i < nseg; ++i) {
        kick[static_cast<size_t>(i)] = k[static_cast<size_t>(i)] / kref > 0.45;
    }
    const double top = percentile(db, 90.0);
    const double span = top - percentile(db, 10.0);
    auto pente = [&](int i) {
        const int a = bounds[static_cast<size_t>(i)], b = bounds[static_cast<size_t>(i + 1)];
        const int n = b - a;
        if (n < 2) {
            return 0.0;
        }
        const int t = std::max(1, n / 3);
        vecd dd;
        for (int x = a; x < b; ++x) {
            dd.push_back(20.0 * std::log10(loud[static_cast<size_t>(x)] + 1e-9));
        }
        return mean(dd, n - t, n) - mean(dd, 0, t);
    };
    std::vector<std::string> lab(static_cast<size_t>(nseg));
    for (int i = 0; i < nseg; ++i) {
        const auto u = static_cast<size_t>(i);
        if (db[u] >= top - 1.5 && span > 3.0) {
            lab[u] = "Drop";
        } else if ((!kick[u] && db[u] < top - 2.0) || db[u] < top - 6.0) {
            lab[u] = "Break";
        } else {
            lab[u] = "Groove";
        }
    }
    if (nseg > 1) {
        lab[0] = "Intro";
        for (int i = 1; i < nseg - 1; ++i) {
            const auto u = static_cast<size_t>(i);
            if (!kick[u] && !kick[0] && db[u] <= db[0] + 5.5 && lab[u] != "Drop") {
                lab[u] = "Intro";
            } else {
                break;
            }
        }
    }
    if (nseg > 2 && lab.back() != "Drop") {
        lab.back() = "Outro";
    }
    for (int i = 1; i < nseg; ++i) {
        if (lab[static_cast<size_t>(i)] == "Drop" && lab[static_cast<size_t>(i - 1)] != "Drop") {
            int j = i - 1, n = 0;
            while (j >= 1 && (lab[static_cast<size_t>(j)] == "Groove" || lab[static_cast<size_t>(j)] == "Break") &&
                    n + (bounds[static_cast<size_t>(j + 1)] - bounds[static_cast<size_t>(j)]) <= 8) {
                const bool retour = strong.count(bounds[static_cast<size_t>(j)]) > 0 && j == i - 1;
                if (pente(j) > 2.0 || retour ||
                        (kick[static_cast<size_t>(j)] && lab[static_cast<size_t>(j)] == "Groove" && j == i - 1 &&
                                db[static_cast<size_t>(j)] < db[static_cast<size_t>(i)] - 2)) {
                    lab[static_cast<size_t>(j)] = "Buildup";
                    n += bounds[static_cast<size_t>(j + 1)] - bounds[static_cast<size_t>(j)];
                    --j;
                } else {
                    break;
                }
            }
        }
    }
    return lab;
}

std::string jsonNum(double x, int prec = 3) {
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.*f", prec, x);
    return buf;
}

} // namespace

SectionAnalysis analyzeSections(const std::vector<float>& x) {
    SectionAnalysis A;
    A.durationSec = static_cast<double>(x.size()) / kAnalysisSampleRate;
    if (x.size() < static_cast<size_t>(kAnalysisSampleRate * 20)) {
        return A; // trop court pour parler de phrases
    }
    Features F = computeFeatures(x);
    vecd env(F.onset.size());
    for (size_t i = 0; i < env.size(); ++i) {
        env[i] = 0.6 * F.onset[i] + 0.4 * F.lowOn[i];
    }
    vecd tt, bb;
    tempoLocal(env, &tt, &bb);
    vecd beats = buildGrid(env, F.lowOn, tt, bb, A.durationSec, &A.tempo);
    double maxRes = 0.0;
    vecd bp;
    for (const auto& s : A.tempo) {
        maxRes = std::max(maxRes, s.residueMs);
        if (s.beats >= 8) {
            bp.push_back(s.bpm);
        }
    }
    A.freeTempo = maxRes > 30.0;
    if (bp.size() >= 3 && *std::max_element(bp.begin(), bp.end()) / *std::min_element(bp.begin(), bp.end()) < 1.09) {
        A.freeTempo = true;
    }
    if (A.freeTempo) {
        beats = followBeats(env, tt, bb);
    }
    if (beats.size() < 16) {
        return A;
    }
    // premier temps audible
    const vecd mx = maximumFilter(F.rms, static_cast<int>(kFps * 0.1));
    double nmax = 0.0;
    vecd niv;
    for (double b : beats) {
        niv.push_back(interpIdx(mx, b));
        nmax = std::max(nmax, niv.back());
    }
    int debut = 0;
    while (debut < sz(niv) && !(niv[static_cast<size_t>(debut)] > 0.05 * nmax)) {
        ++debut;
    }
    if (debut >= sz(niv)) {
        debut = 0;
    }
    Downbeats DB = findDownbeats(beats, F, debut);
    const int nb = sz(beats);
    // confiance locale de la phase
    const double sd2 = stddev(DB.d) * 2 + 1e-9;
    vecd conf(static_cast<size_t>(nb));
    for (int i = 0; i < nb; ++i) {
        const int a = std::max(0, i - 8), b = std::min(nb, i + 8);
        double sc[4] = {0, 0, 0, 0};
        for (int k = a; k < b; ++k) {
            for (int sh = 0; sh < 4; ++sh) {
                if (((DB.state[static_cast<size_t>(k)] - sh) % 4 + 4) % 4 == 0) {
                    sc[sh] += DB.d[static_cast<size_t>(k)];
                }
            }
        }
        conf[static_cast<size_t>(i)] = (sc[0] - std::max({sc[1], sc[2], sc[3]})) / sd2;
    }
    veci down;
    for (int i = 0; i < nb; ++i) {
        if (DB.state[static_cast<size_t>(i)] == 0) {
            down.push_back(i);
        }
    }
    if (down.size() < 4) {
        return A;
    }
    for (size_t k = 0; k + 1 < down.size(); ++k) {
        const int a = down[k], b = down[k + 1];
        if (b - a != 4 && a >= 4 && b <= nb - 4) {
            IrregularBar ib;
            ib.timeSec = beats[static_cast<size_t>(a)] / kFps;
            ib.beats = b - a;
            ib.confidence = std::min(conf[static_cast<size_t>(std::max(0, a - 4))], conf[static_cast<size_t>(std::min(nb - 1, b + 4))]);
            A.irregular.push_back(ib);
        }
    }
    vecd bars;
    if (down[0] > debut) {
        bars.push_back(beats[static_cast<size_t>(debut)]);
    }
    for (int i : down) {
        bars.push_back(beats[static_cast<size_t>(i)]);
    }
    bars.push_back(static_cast<double>(F.frames - 1));
    veci anchors{0};
    for (const auto& ib : A.irregular) {
        if (ib.confidence >= 1.0) {
            anchors.push_back(static_cast<int>(std::lower_bound(bars.begin(), bars.end(), ib.timeSec * kFps + 1) - bars.begin()));
        }
    }
    for (size_t s = 1; s < A.tempo.size(); ++s) {
        anchors.push_back(static_cast<int>(std::lower_bound(bars.begin(), bars.end(), A.tempo[s].startSec * kFps - 1) - bars.begin()));
    }
    std::set<int> strong;
    for (int i : DB.events) {
        if (DB.state[static_cast<size_t>(i)] == 0) {
            int j = static_cast<int>(std::lower_bound(bars.begin(), bars.end(), beats[static_cast<size_t>(i)] - 1) - bars.begin());
            // basse qui entre UNE mesure avant la fin d'une phrase de 8 mesures :
            // mesure d'appel, la section commence a la mesure suivante
            int prec = 0;
            for (int a : anchors) {
                if (a < j) {
                    prec = std::max(prec, a);
                }
            }
            if ((j - prec) % 8 == 7) {
                ++j;
            }
            if (j > 0 && j < sz(bars) - 1) {
                strong.insert(j);
                anchors.push_back(j);
            }
        }
    }
    SectionsRaw SR = sectionsRaw(bars, F, anchors, strong);
    std::vector<std::string> lab = labelSections(SR.bounds, SR.kickp, SR.loud, SR.strong);
    veci bounds = SR.bounds;
    const veci phr = bounds;
    // petits morceaux isoles absorbes (sauf vrai passage d'edit)
    bool changed = true;
    while (changed) {
        changed = false;
        for (size_t i = 1; i + 1 < lab.size(); ++i) {
            const int L = bounds[i + 1] - bounds[i];
            if (L <= 4 && lab[i - 1] == lab[i + 1] && lab[i] != lab[i - 1] && SR.strong.count(bounds[i + 1]) == 0) {
                lab[i] = lab[i - 1];
                changed = true;
            }
        }
    }
    // une case par section
    veci b2{bounds[0]};
    std::vector<std::string> l2;
    for (size_t i = 0; i < lab.size(); ++i) {
        if (!l2.empty() && lab[i] == l2.back()) {
            b2.back() = bounds[i + 1];
        } else {
            l2.push_back(lab[i]);
            b2.push_back(bounds[i + 1]);
        }
    }
    for (size_t i = 0; i + 1 < b2.size(); ++i) {
        Section s;
        s.startSec = bars[static_cast<size_t>(b2[i])] / kFps;
        s.endSec = bars[static_cast<size_t>(b2[i + 1])] / kFps;
        s.bars = b2[i + 1] - b2[i];
        s.label = l2[i];
        for (int p : phr) {
            if (p > b2[i] && p < b2[i + 1]) {
                s.phrases.push_back(bars[static_cast<size_t>(p)] / kFps);
            }
        }
        A.sections.push_back(s);
    }
    for (double b : beats) {
        A.beats.push_back(b / kFps);
    }
    for (int i : down) {
        A.downbeats.push_back(beats[static_cast<size_t>(i)] / kFps);
    }
    return A;
}

std::string toJson(const SectionAnalysis& a, bool edited) {
    std::string s = "{\"version\":" + std::to_string(kSectionAnalysisVersion) +
            ",\"edited\":" + (edited ? "true" : "false") +
            ",\"duree\":" + jsonNum(a.durationSec) +
            ",\"tempo_libre\":" + (a.freeTempo ? "true" : "false") + ",\"tempo\":[";
    for (size_t i = 0; i < a.tempo.size(); ++i) {
        s += (i ? "," : "") + std::string("{\"debut\":") + jsonNum(a.tempo[i].startSec) +
                ",\"bpm\":" + jsonNum(a.tempo[i].bpm, 2) + ",\"temps\":" + std::to_string(a.tempo[i].beats) + "}";
    }
    s += "],\"irregulieres\":[";
    for (size_t i = 0; i < a.irregular.size(); ++i) {
        s += (i ? "," : "") + std::string("{\"t\":") + jsonNum(a.irregular[i].timeSec, 2) +
                ",\"temps\":" + std::to_string(a.irregular[i].beats) +
                ",\"confiance\":" + jsonNum(a.irregular[i].confidence, 2) + "}";
    }
    s += "],\"sections\":[";
    for (size_t i = 0; i < a.sections.size(); ++i) {
        const auto& x = a.sections[i];
        s += (i ? "," : "") + std::string("{\"debut\":") + jsonNum(x.startSec) + ",\"fin\":" + jsonNum(x.endSec) +
                ",\"mesures\":" + std::to_string(x.bars) + ",\"label\":\"" + x.label + "\",\"phrases\":[";
        for (size_t k = 0; k < x.phrases.size(); ++k) {
            s += (k ? "," : "") + jsonNum(x.phrases[k]);
        }
        s += "]}";
    }
    s += "],\"downbeats\":[";
    for (size_t i = 0; i < a.downbeats.size(); ++i) {
        s += (i ? "," : "") + jsonNum(a.downbeats[i], 4);
    }
    s += "],\"beats\":[";
    for (size_t i = 0; i < a.beats.size(); ++i) {
        s += (i ? "," : "") + jsonNum(a.beats[i], 4);
    }
    s += "]}";
    return s;
}

} // namespace mondj
