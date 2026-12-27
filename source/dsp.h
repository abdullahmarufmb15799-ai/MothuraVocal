#pragma once
#include "params.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace mv {
constexpr double kPi = 3.14159265358979323846;
inline double dbToLin(double d) { return std::pow(10.0, d / 20.0); }
inline double linToDb(double l) { return 20.0 * std::log10(std::max(l, 1e-9)); }
inline double coef(double ms, double sr) { return std::exp(-1.0 / (ms * 0.001 * sr)); }

// RBJ cookbook biquad, transposed direct form II, stereo state.
struct Biquad {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1[2]{}, z2[2]{};
    void set(double B0, double B1, double B2, double A0, double A1, double A2) {
        b0 = B0/A0; b1 = B1/A0; b2 = B2/A0; a1 = A1/A0; a2 = A2/A0;
    }
    double run(double x, int c) {
        double y = b0*x + z1[c];
        z1[c] = b1*x - a1*y + z2[c];
        z2[c] = b2*x - a2*y;
        return y;
    }
    void reset() { z1[0] = z1[1] = z2[0] = z2[1] = 0; }
    void highpass(double f, double q, double sr) {
        double w = 2*kPi*f/sr, c = std::cos(w), al = std::sin(w)/(2*q);
        set((1+c)/2, -(1+c), (1+c)/2, 1+al, -2*c, 1-al);
    }
    void peak(double f, double q, double db, double sr) {
        double A = std::pow(10, db/40), w = 2*kPi*f/sr, c = std::cos(w), al = std::sin(w)/(2*q);
        set(1+al*A, -2*c, 1-al*A, 1+al/A, -2*c, 1-al/A);
    }
    void shelf(double f, double db, double sr, bool high) {
        double A = std::pow(10, db/40), w = 2*kPi*f/sr, c = std::cos(w);
        double k = 2*std::sqrt(A)*std::sin(w)/std::sqrt(2.0), s = high ? 1 : -1;
        set(A*((A+1)+s*(A-1)*c+k), -2*s*A*((A-1)+s*(A+1)*c), A*((A+1)+s*(A-1)*c-k),
            (A+1)-s*(A-1)*c+k, 2*s*((A-1)-s*(A+1)*c), (A+1)-s*(A-1)*c-k);
    }
};

struct Delay {
    std::vector<double> buf; int w = 0;
    void init(int n) { buf.assign(std::max(n, 4), 0.0); w = 0; }
    void push(double x) { buf[w] = x; if (++w >= (int)buf.size()) w = 0; }
    // d = 1 returns the most recently pushed sample
    double read(double d) const {
        int n = (int)buf.size();
        d = std::clamp(d, 1.0, (double)n - 2);
        double p = w - d; if (p < 0) p += n;
        int i = (int)p; double f = p - i;
        return buf[i % n]*(1-f) + buf[(i+1) % n]*f;
    }
};

// 8-line feedback delay network with Householder mixing and damping.
struct Reverb {
    std::array<Delay, 8> d; std::array<int, 8> len{}; std::array<double, 8> lp{}, g{};
    Delay preL, preR; double damp = 0, pre = 1;
    void init(double sr) {
        const double ms[8] = {29.7, 37.1, 41.1, 43.7, 53.3, 59.9, 67.7, 73.1};
        for (int i = 0; i < 8; ++i) { len[i] = (int)(ms[i]*0.001*sr); d[i].init(len[i] + 4); lp[i] = 0; }
        preL.init((int)(0.16*sr)); preR.init((int)(0.16*sr));
    }
    void set(double decay, double preMs, double tone, double sr) {
        for (int i = 0; i < 8; ++i) g[i] = std::pow(10.0, -3.0*len[i]/(decay*sr));
        damp = std::exp(-2*kPi*tone/sr);
        pre = 1 + preMs*0.001*sr;
    }
    void process(double inL, double inR, double& outL, double& outR) {
        preL.push(inL); preR.push(inR);
        double l = preL.read(pre), r = preR.read(pre);
        double v[8], sum = 0;
        for (int i = 0; i < 8; ++i) {
            double x = d[i].read(len[i]);
            lp[i] = x + damp*(lp[i] - x);
            v[i] = lp[i]; sum += v[i];
        }
        outL = 0.5*(v[0] - v[2] + v[4] - v[6]);
        outR = 0.5*(v[1] - v[3] + v[5] - v[7]);
        sum *= 0.25;
        for (int i = 0; i < 8; ++i) d[i].push((v[i] - sum)*g[i] + 0.35*((i & 1) ? r : l));
    }
};

// Look-ahead limiter with 4x inter-sample peak detection.
struct Limiter {
    static constexpr int kTaps = 32, kHalf = kTaps/2;
    int look = 0; Delay dl, dr; std::vector<double> mins, avg; int pos = 0;
    double fir[3][kTaps]{}, hist[2][kTaps]{}, sum = 0, env = 1, rel = 0;
    int latency() const { return look + kHalf - 1; }
    void init(double sr) {
        look = std::max(8, (int)(0.002*sr));
        dl.init(latency() + 4); dr.init(latency() + 4);
        mins.assign(look, 1.0); avg.assign(look, 1.0); sum = look; pos = 0; env = 1;
        rel = coef(80, sr);
        for (auto& h : hist) for (double& v : h) v = 0;
        for (int p = 0; p < 3; ++p) {
            double frac = (p+1)/4.0, total = 0;
            for (int k = 0; k < kTaps; ++k) {
                double t = k - (kHalf - 1) - frac;
                double s = std::sin(kPi*t)/(kPi*t), win = 0.5 + 0.5*std::cos(kPi*t/kHalf);
                fir[p][k] = s*win; total += s*win;
            }
            for (double& v : fir[p]) v /= total;
        }
    }
    // returns gain applied (linear)
    double process(double& l, double& r, double ceil) {
        double in[2] = {l, r}, peak = 0;
        for (int c = 0; c < 2; ++c) {
            for (int k = 0; k < kTaps-1; ++k) hist[c][k] = hist[c][k+1];
            hist[c][kTaps-1] = in[c];
            peak = std::max(peak, std::abs(hist[c][kHalf-1]));
            for (auto& f : fir) {
                double y = 0;
                for (int k = 0; k < kTaps; ++k) y += f[k]*hist[c][k];
                peak = std::max(peak, std::abs(y));
            }
        }
        mins[pos] = peak > ceil ? ceil/peak : 1.0;
        double mn = 1.0; for (double v : mins) mn = std::min(mn, v);
        env = mn < env ? mn : mn + rel*(env - mn);
        sum += env - avg[pos]; avg[pos] = env;
        if (++pos >= look) pos = 0;
        double gain = std::min(1.0, sum/look);
        dl.push(l); dr.push(r);
        l = std::clamp(dl.read(latency() + 1)*gain, -ceil, ceil);
        r = std::clamp(dr.read(latency() + 1)*gain, -ceil, ceil);
        return gain;
    }
};

struct Chain {
    double sr = 48000;
    std::array<double, kNumParams> target{}, cur{};
    Biquad hpf, mud, harsh, essHp, body, presence, air, dlyHp, dlyLp, revHp;
    Biquad dc[2];
    Delay dbl, echoL, echoR, bypL, bypR; Reverb reverb; Limiter limiter;
    double gateEnv = 0, gateGain = 1, essEnv = 0, compGr = 0, levEnv = 0, levGr = 0;
    double satX[2]{}, satF[2]{}, lfo = 0, echoTime = 0;
    float meterComp = 0, meterLimit = 0, meterOut = -90;

    Chain() { for (int i = 0; i < kNumParams; ++i) target[i] = cur[i] = kInfo[i].def; }
    void set(int id, double plain) { if (id >= 0 && id < kNumParams) target[id] = plain; }
    int latency() const { return limiter.latency(); }

    void prepare(double sampleRate) {
        sr = sampleRate;
        cur = target;
        for (Biquad* b : {&hpf,&mud,&harsh,&essHp,&body,&presence,&air,&dlyHp,&dlyLp,&revHp}) b->reset();
        dbl.init((int)(0.05*sr)); echoL.init((int)(0.85*sr)); echoR.init((int)(0.85*sr));
        reverb.init(sr); limiter.init(sr);
        bypL.init(latency() + 4); bypR.init(latency() + 4);
        gateEnv = essEnv = compGr = levEnv = levGr = 0; gateGain = 1; lfo = 0;
        satX[0] = satX[1] = 0.15; satF[0] = satF[1] = logCosh(0.15);
        dc[0].highpass(10, 0.707, sr); dc[1] = dc[0]; dc[0].reset(); dc[1].reset();
        echoTime = cur[kDelayTime]*0.001*sr;
        dlyHp.highpass(250, 0.707, sr); revHp.highpass(180, 0.707, sr);
        double w = std::exp(-2*kPi*4000/sr); dlyLp.set(1-w, 0, 0, 1, -w, 0);
        update();
    }
    void update() {
        double ny = 0.45*sr;
        hpf.highpass(cur[kHpf], 0.707, sr);
        mud.peak(cur[kMudFreq], 1.1, cur[kMud], sr);
        harsh.peak(3200, 1.6, cur[kHarsh], sr);
        essHp.highpass(std::min(cur[kDeessFreq], ny), 0.707, sr);
        body.shelf(200, cur[kBody], sr, false);
        presence.peak(std::min(4800.0, ny), 0.8, cur[kPresence], sr);
        air.shelf(std::min(11000.0, ny), cur[kAir], sr, true);
        reverb.set(cur[kRevDecay], cur[kRevPre], cur[kRevTone], sr);
    }
    static double logCosh(double x) { double a = std::abs(x); return a + std::log1p(std::exp(-2*a)) - std::log(2.0); }

    void process(const float* inL, const float* inR, float* outL, float* outR, int n) {
        meterComp = meterLimit = 0; double pk = 0;
        for (int start = 0; start < n; start += 32) {
            int len = std::min(32, n - start);
            // smooth parameters once per 32 samples
            double a = 1 - std::exp(-len/(0.02*sr));
            for (int i = 0; i < kNumParams; ++i) cur[i] += a*(target[i] - cur[i]);
            update();
            block(inL+start, inR+start, outL+start, outR+start, len, pk);
        }
        meterOut = (float)linToDb(pk);
    }

    void block(const float* inL, const float* inR, float* outL, float* outR, int n, double& pk) {
        const double inG = dbToLin(cur[kInput]), makeup = dbToLin(cur[kMakeup]);
        const double loud = dbToLin(cur[kLoud]), ceil = dbToLin(cur[kCeiling]), outG = dbToLin(cur[kOutput]);
        const double gAtt = coef(1, sr), gRel = coef(120, sr), eAtt = coef(0.5, sr), eRel = coef(60, sr);
        const double cAtt = coef(5, sr), cRel = coef(90, sr), lvDet = coef(30, sr);
        const double lAtt = coef(60, sr), lRel = coef(600, sr), tSm = coef(120, sr);
        const double slope = 1 - 1/cur[kCompRatio], drive = 1 + cur[kWarmth]*0.025;
        const double warm = std::min(1.0, cur[kWarmth]/50), dblAmt = cur[kDouble]*0.006;
        const double dMix = cur[kDelayMix]*0.01, fb = cur[kDelayFb]*0.01, rMix = cur[kRevMix]*0.01;
        const bool gateOn = target[kGate] > -79.5, bypass = target[kBypass] > 0.5;

        for (int i = 0; i < n; ++i) {
            const double rawL = inL[i], rawR = inR[i];
            double s[2] = {rawL*inG, rawR*inG};
            for (int c = 0; c < 2; ++c) s[c] = harsh.run(mud.run(hpf.run(s[c], c), c), c);

            // gate (downward expander)
            double lvl = std::max(std::abs(s[0]), std::abs(s[1]));
            gateEnv = lvl > gateEnv ? lvl : lvl + gRel*(gateEnv - lvl);
            double want = 1;
            if (gateOn) { double under = cur[kGate] - linToDb(gateEnv);
                          if (under > 0) want = dbToLin(-std::min(30.0, under*2)); }
            gateGain = want + (want > gateGain ? gAtt : gRel)*(gateGain - want);
            s[0] *= gateGain; s[1] *= gateGain;

            // split-band de-esser: threshold follows the voice level, so it is level independent
            double h[2] = {essHp.run(s[0], 0), essHp.run(s[1], 1)};
            double hl = std::max(std::abs(h[0]), std::abs(h[1]));
            essEnv = hl > essEnv ? hl + eAtt*(essEnv - hl) : hl + eRel*(essEnv - hl);
            double excess = linToDb(essEnv) - std::max(-50.0, linToDb(gateEnv) - 14);
            double essCut = excess > 0 ? std::min(12.0, excess)*cur[kDeess]*0.01 : 0;
            double eg = dbToLin(-essCut) - 1;
            s[0] += h[0]*eg; s[1] += h[1]*eg;

            // fast compressor, soft knee
            lvl = std::max(std::abs(s[0]), std::abs(s[1]));
            double over = linToDb(lvl) - cur[kCompThresh];
            double gr = over <= -3 ? 0 : over >= 3 ? over*slope : (over+3)*(over+3)/12*slope;
            compGr = gr + (gr > compGr ? cAtt : cRel)*(compGr - gr);
            // slow leveler (opto style)
            double p = lvl*lvl*std::pow(10.0, -compGr/10);
            levEnv = p + lvDet*(levEnv - p);
            double lo = 10*std::log10(levEnv + 1e-12) - (cur[kCompThresh] - 6);
            double lg = lo > 0 ? lo*0.6*cur[kLeveler]*0.01 : 0;
            levGr = lg + (lg > levGr ? lAtt : lRel)*(levGr - lg);
            double cg = dbToLin(-(compGr + levGr))*makeup;
            meterComp = std::max(meterComp, (float)(compGr + levGr));

            for (int c = 0; c < 2; ++c) {
                double x = s[c]*cg;
                // warmth: antiderivative anti-aliased tanh; only the added harmonics are mixed in
                double u = x*drive + 0.15, F = logCosh(u), du = u - satX[c];
                double y = std::abs(du) > 1e-5 ? (F - satF[c])/du : std::tanh(0.5*(u + satX[c]));
                double lin = 0.5*(u + satX[c]);
                x += warm*(y - std::tanh(0.15) - (1 - std::tanh(0.15)*std::tanh(0.15))*(lin - 0.15))/drive;
                satX[c] = u; satF[c] = F;
                x = dc[c].run(x, 0);
                s[c] = air.run(presence.run(body.run(x, c), c), c);
            }

            // doubler: two slowly modulated short delays, hard left / right
            double mono = 0.5*(s[0] + s[1]);
            dbl.push(mono);
            lfo += 2*kPi*0.35/sr; if (lfo > 2*kPi) lfo -= 2*kPi;
            double d1 = dbl.read((0.017 + 0.0015*std::sin(lfo))*sr);
            double d2 = dbl.read((0.026 + 0.0018*std::cos(lfo*1.0))*sr);
            double L = s[0] + dblAmt*(d1 - 0.35*d2), R = s[1] + dblAmt*(d2 - 0.35*d1);

            // ping-pong echo
            double tt = cur[kDelayTime]*0.001*sr;
            echoTime = tt + tSm*(echoTime - tt);
            double eL = echoL.read(echoTime), eR = echoR.read(echoTime);
            double send = dlyLp.run(dlyHp.run(mono, 0), 0);
            echoL.push(send + eR*fb); echoR.push(eL*fb);

            // reverb, fed by the dry vocal plus a little of the echo
            double wl, wr;
            reverb.process(revHp.run(s[0] + 0.3*dMix*eL, 0), revHp.run(s[1] + 0.3*dMix*eR, 1), wl, wr);
            L += dMix*eL + rMix*wl; R += dMix*eR + rMix*wr;

            L *= loud; R *= loud;
            double g = limiter.process(L, R, ceil);
            meterLimit = std::max(meterLimit, (float)-linToDb(g));
            L *= outG; R *= outG;

            // bypass is delayed by the same latency so the host stays in sync
            bypL.push(rawL); bypR.push(rawR);
            if (bypass) { L = bypL.read(latency() + 1); R = bypR.read(latency() + 1); }
            pk = std::max({pk, std::abs(L), std::abs(R)});
            outL[i] = (float)L; outR[i] = (float)R;
        }
    }
};
} // namespace mv
