#include "Engine.h"

namespace tf
{
static constexpr float pi = juce::MathConstants<float>::pi;

float lfoShapeValue (int shape, float p)
{
    switch (shape)
    {
        case 0:  return std::sin (2 * pi * p);
        case 1:  return p < 0.25f ? 4 * p : p < 0.75f ? 2 - 4 * p : 4 * p - 4;
        case 2:  return 1 - 2 * p;
        case 3:  return 2 * p - 1;
        case 4:  return p < 0.5f ? 1.0f : -1.0f;
        default: return 0;
    }
}

static inline float cubic (const float* d, float x) noexcept
{
    const int i = (int) x; const float t = x - (float) i;
    const float a = d[i - 1], b = d[i], c = d[i + 1], e = d[i + 2];
    return b + 0.5f * t * (c - a + t * (2 * a - 5 * b + 4 * c - e + t * (3 * (b - c) + e - a)));
}
static inline float wrap (float p) noexcept { p -= std::floor (p); return p < 1.0f ? p : 0.0f; }
static inline float softClip (float x) noexcept
{
    x = juce::jlimit (-3.0f, 3.0f, x);
    return x * (27 + x * x) / (27 + 9 * x * x);
}

//==============================================================================
void Voice::start (const Shared& s, int newNote, float vel, float fromPitch, bool retrigger, juce::Random& rng)
{
    note = newNote; velocity = vel; held = true; sustained = false;
    target = (float) newNote;
    if (fromPitch >= 0 && s.v[glide] > 0.001f) pitch = fromPitch; else pitch = target;
    if (! retrigger && active && env[0].stage != 3) return;     // legato: only the pitch moves

    const bool wasActive = active;
    active = true; dying = false; dieGain = 1;
    randomSource = rng.nextFloat() * 2 - 1;
    lfoSeed = rng.nextInt();
    for (int i = 0; i < numLfos; ++i)
        lfoPhase[i] = (int) s.v[lfo1_mode + i * lfoStride] == 1 ? s.lfoCycles[i] : 0;
    for (auto& e : env) e.stage = 1;
    if (wasActive) return;          // a mono retrigger keeps phases, so it does not click

    for (auto& e : env) e.value = 0;
    fresh = true; subPhase = 0;
    for (int o = 0; o < 2; ++o)
        for (int u = 0; u < 16; ++u)
            phase[o][u] = wrap (s.v[a_phase + o * oscStride] + s.v[a_rand + o * oscStride] * rng.nextFloat());
    juce::zeromem (ic, sizeof (ic));
    juce::zeromem (history, sizeof (history));
    noiseLow[0] = noiseLow[1] = 0;
}

void Voice::release()
{
    held = sustained = false;
    for (auto& e : env) if (e.stage != 0) e.stage = 3;
}

void Voice::stepEnv (const Shared& s, int index, int n, float* out)
{
    auto& e = env[index];
    const int base = env1_a + index * envStride;
    const float sr = (float) s.sampleRate;
    const float attack = 1.0f / juce::jmax (1.0f, s.v[base] * sr + 0.0005f * sr);
    const float decay = 1 - std::exp (-5.0f / (s.v[base + 1] * sr));
    const float rel = 1 - std::exp (-5.0f / (s.v[base + 3] * sr));
    const float sustain = s.v[base + 2];

    for (int i = 0; i < n; ++i)
    {
        if (e.stage == 1) { e.value += attack; if (e.value >= 1) { e.value = 1; e.stage = 2; } }
        else if (e.stage == 2) e.value += (sustain - e.value) * decay;
        else if (e.stage == 3) { e.value -= e.value * rel; if (e.value < 1.0e-4f) { e.value = 0; e.stage = 0; } }
        if (out != nullptr) out[i] = e.value;
    }
    envOut[index] = e.value;
}

float Voice::lfo (const Shared& s, int i, int n)
{
    const int base = lfo1_shape + i * lfoStride;
    const int shape = (int) s.v[base], mode = (int) s.v[base + 4];
    double p = lfoPhase[i];
    if (mode == 1) p = s.lfoCycles[i];
    if (mode == 2) p = juce::jmin (p, 0.99999);
    lfoPhase[i] = p + s.lfoInc[i] * n;

    const double cycle = std::floor (p);
    const float x = (float) (p - cycle);
    if (shape == lfoRandom)
        return juce::Random ((juce::int64) cycle * 7919 + (mode == 1 ? i : lfoSeed)).nextFloat() * 2 - 1;
    if (shape == lfoDrawn)
    {
        const float f = x * lfoTableSize; const int k = juce::jmin (lfoTableSize - 1, (int) f);
        const float a = s.drawn[i][(size_t) k].load (std::memory_order_relaxed);
        const float b = s.drawn[i][(size_t) k + 1].load (std::memory_order_relaxed);
        return a + (b - a) * (f - (float) k);
    }
    return lfoShapeValue (shape, x);
}

void Voice::oscillator (const Shared& s, int o, int n, float motionGain, float* mono, float* outL, float* outR, const float* other)
{
    auto val = [&] (int p) { p += o * oscStride; const int d = destForParam (p); return d > 0 ? modValue[d] : s.v[p]; };

    const auto& table = *s.table[o];
    const int warp = (int) s.v[a_warp + o * oscStride];
    const int uni = juce::jlimit (1, 16, (int) s.v[a_uni + o * oscStride]);
    const float semis = pitch + s.bendSemis + 12 * s.v[a_oct + o * oscStride] + val (a_semi) + val (a_fine) * 0.01f;
    const float cps = juce::jmin (0.45f, 440 * std::exp2 ((semis - 69) / 12) / (float) s.sampleRate);

    const float warpAmt = val (a_warpamt), pos = val (a_pos);
    if (fresh) { lastWarp[o] = warpAmt; lastPos[o] = pos; }

    // Warping speeds up part of the cycle, so use a narrower table to keep aliasing down.
    float speed = 1;
    if (warp == 1) speed = 1 + 7 * warpAmt;
    if (warp == 2) speed = std::sqrt (0.5f / (0.5f - 0.48f * warpAmt));
    if (warp == 3) speed = std::sqrt (1 / (1 - 0.95f * warpAmt));
    if (warp == 4) speed = 1 + warpAmt;
    if (warp == 6) speed = 1 + 2 * warpAmt;
    const auto& level = table.levelFor (cps * speed);

    const float* wave0[chunkSize]; const float* wave1[chunkSize]; float morph[chunkSize], amount[chunkSize];
    const float step = 1.0f / (float) n;
    for (int i = 0; i < n; ++i)
    {
        const float t = (float) (i + 1) * step;
        const float f = (lastPos[o] + (pos - lastPos[o]) * t) * (float) (table.numFrames - 1);
        const int k = juce::jlimit (0, table.numFrames - 1, (int) f);
        wave0[i] = level.frame (k); wave1[i] = level.frame (juce::jmin (k + 1, table.numFrames - 1));
        morph[i] = f - (float) k;
        amount[i] = lastWarp[o] + (warpAmt - lastWarp[o]) * t;
    }
    lastPos[o] = pos; lastWarp[o] = warpAmt;

    const float det = val (a_det), blend = val (a_blend), width = val (a_width), pan = val (a_pan);
    const float gain = val (a_level) * val (a_level) * motionGain;
    float weights[16], power = 0;
    for (int u = 0; u < uni; ++u)
    {
        const bool centre = std::abs (2 * u - (uni - 1)) <= 1;
        weights[u] = uni <= 2 ? 1.0f : centre ? 1.0f - 0.6f * blend : 0.05f + 0.95f * blend;
        power += weights[u] * weights[u];
    }
    const float norm = 1 / std::sqrt (power);
    const float size = (float) level.size;

    auto run = [&] (auto&& warped)
    {
        for (int u = 0; u < uni; ++u)
        {
            const float x = uni == 1 ? 0.0f : 2.0f * (float) u / (float) (uni - 1) - 1;
            const int pair = juce::jmin (u, uni - 1 - u);
            const float inc = cps * std::exp2 (x * det * det / 12);
            const float place = juce::jlimit (-1.0f, 1.0f, pan + ((pair & 1) ? -x : x) * width);
            const float g = weights[u] * norm;
            const float gl = gain * g * std::cos ((place + 1) * pi / 4) * 1.41421f, gr = gain * g * std::sin ((place + 1) * pi / 4) * 1.41421f;
            if (fresh) { lastGainL[o][u] = gl; lastGainR[o][u] = gr; }
            float l = lastGainL[o][u], r = lastGainR[o][u];
            const float dl = (gl - l) * step, dr = (gr - r) * step;
            float p = phase[o][u];
            for (int i = 0; i < n; ++i)
            {
                const float at = warped (p, amount[i], i) * size;
                const float a = cubic (wave0[i], at), y = a + (cubic (wave1[i], at) - a) * morph[i];
                l += dl; r += dr;
                mono[i] += y * g; outL[i] += y * l; outR[i] += y * r;
                p += inc; if (p >= 1) p -= 1;
            }
            phase[o][u] = p; lastGainL[o][u] = gl; lastGainR[o][u] = gr;
        }
        // Unison voices that are switched on later start from silence instead of an old gain.
        for (int u = uni; u < 16; ++u) lastGainL[o][u] = lastGainR[o][u] = 0;
    };

    switch (warp)
    {
        case 1:  run ([] (float p, float m, int) { return wrap (p * (1 + 7 * m)); }); break;
        case 2:  run ([] (float p, float m, int) { const float c = 0.5f - 0.48f * m; return p < c ? 0.5f * p / c : 0.5f + 0.5f * (p - c) / (1 - c); }); break;
        case 3:  run ([] (float p, float m, int) { return juce::jmin (1.0f, p / (1 - 0.95f * m)); }); break;
        case 4:  run ([] (float p, float m, int) { return p + m * ((p < 0.5f ? 2 * p : 2 - 2 * p) - p); }); break;
        case 5:  run ([] (float p, float m, int) { const float q = std::exp2 (8 - 6.5f * m); return m < 0.001f ? p : std::floor (p * q) / q; }); break;
        case 6:  run ([other] (float p, float m, int i) { return wrap (p + m * m * 2 * other[i]); }); break;
        default: run ([] (float p, float, int) { return p; }); break;
    }

    if (warp == 7)
        for (int i = 0; i < n; ++i)
        {
            const float k = 1 + amount[i] * (1.6f * other[i] - 1);
            mono[i] *= k; outL[i] *= k; outR[i] *= k;
        }
}

void Voice::filter (const Shared& s, int n, float* l, float* r)
{
    auto val = [&] (int p) { return modValue[destForParam (p)]; };
    const int type = (int) s.v[flt_type];
    const float hz = juce::jlimit (16.0f, juce::jmin (20000.0f, (float) s.sampleRate * 0.45f),
                                   val (flt_cut) * std::exp2 (s.v[flt_key] * (pitch - 60) / 12));
    const float g1 = std::tan (pi * hz / (float) s.sampleRate);
    const float res = val (flt_res), k1 = 2 - 1.94f * std::sqrt (res);
    const float drive1 = val (flt_drive), mix1 = val (flt_mix);
    if (fresh) { lastG = g1; lastK = k1; lastDrive = drive1; lastMix = mix1; }
    const bool steep = type == 1 || type == 3 || type == 5;
    const int shape = type <= 1 ? 0 : type <= 3 ? 1 : type <= 5 ? 2 : 3;
    const bool driven = lastDrive > 0.001f || drive1 > 0.001f;

    float* ch[2] = { l, r };
    for (int i = 0; i < n; ++i)
    {
        const float t = (float) (i + 1) / (float) n;
        const float g = lastG + (g1 - lastG) * t, k = lastK + (k1 - lastK) * t;
        const float mix = lastMix + (mix1 - lastMix) * t;
        const float d = lastDrive + (drive1 - lastDrive) * t;
        const float pre = 1 + 11 * d * d, post = 1 / std::pow (pre, 0.6f);
        for (int c = 0; c < 2; ++c)
        {
            const float in = ch[c][i];
            float x = driven ? in + (softClip (in * pre * 1.5f) * post / 1.5f * 1.15f - in) * juce::jmin (1.0f, d * 8) : in;
            for (int stage = 0; stage < (steep ? 2 : 1); ++stage)
            {
                const float q = stage == 0 ? k : 1.3f + 0.35f * k;   // one resonant stage, one gentle
                float* z = ic[c][stage];
                const float hp = (x - (q + g) * z[0] - z[1]) / (1 + g * (g + q));
                const float bp = g * hp + z[0], lp = g * bp + z[1];
                // Soft limiting inside the loop keeps high resonance musical rather than explosive.
                z[0] = g * hp + bp; z[1] = g * bp + lp;
                if (std::abs (z[0]) > 1.5f) z[0] = (z[0] > 0 ? 1.0f : -1.0f) * (1.5f + softClip (std::abs (z[0]) - 1.5f));
                x = shape == 0 ? lp : shape == 1 ? hp : shape == 2 ? bp * q : hp + lp;
            }
            ch[c][i] = in + (x - in) * mix;
        }
    }
    lastG = g1; lastK = k1; lastDrive = drive1; lastMix = mix1;
}

void Voice::render (const Shared& s, int n, float* left, float* right, juce::Random& rng)
{
    float amp[chunkSize];
    stepEnv (s, 0, n, amp);
    stepEnv (s, 1, n, nullptr);
    stepEnv (s, 2, n, nullptr);

    if (s.v[glide] > 0.001f) pitch += (target - pitch) * (1 - std::exp (-4.0f * (float) n / (s.v[glide] * (float) s.sampleRate)));
    else pitch = target;

    const float src[numSources] = { 0, envOut[0], envOut[1], envOut[2], lfo (s, 0, n), lfo (s, 1, n), lfo (s, 2, n),
        s.v[macro1], s.v[macro2], s.v[macro3], s.v[macro4], velocity, (pitch - 60) / 60, s.wheel, s.pressure, randomSource };

    float offset[numDests] {};
    for (int i = 0; i < s.activeSlots; ++i) offset[s.slots[i].dst] += src[s.slots[i].src] * s.slots[i].amt;
    for (int d = 1; d < numDests; ++d)
    {
        const int p = destParams[d];
        modValue[d] = s.modulated[d] ? fromNorm (specs[p], s.norm[p] + offset[d]) : s.v[p];
    }

    float motionGain[2] { 1, 1 };
    if (s.v[mot_on] > 0.5f)
    {
        const float amount = modValue[destForParam (mot_amt)]; const int mode = (int) s.v[mot_mode];
        if (mode == motMorph)
        {
            const float x = (0.5f + 0.5f * amount * s.motion) * pi / 2;     // equal-power blend from A to B
            motionGain[0] = std::cos (x); motionGain[1] = std::sin (x);
        }
        else
            for (int o = 0; o < 2; ++o)
            {
                float& pos = modValue[destForParam (a_pos + o * oscStride)];
                pos = motionPosition (pos, amount, o == 1 && mode == motOpposite ? -s.motion : s.motion);
            }
    }

    float mono[2][chunkSize] {}, wetL[chunkSize] {}, wetR[chunkSize] {}, dryL[chunkSize] {}, dryR[chunkSize] {};
    auto usesOther = [&] (int o) { return (int) s.v[a_warp + o * oscStride] >= 6; };
    const int first = usesOther (0) && ! usesOther (1) ? 1 : 0;     // the modulator goes first
    for (int k = 0; k < 2; ++k)
    {
        const int o = k == 0 ? first : 1 - first;
        if (s.v[a_on + o * oscStride] < 0.5f) continue;
        const bool toFilter = s.v[a_filt + o * oscStride] > 0.5f;
        oscillator (s, o, n, motionGain[o], mono[o], toFilter ? wetL : dryL, toFilter ? wetR : dryR, k == 0 ? history[1 - o] : mono[1 - o]);
    }
    std::copy_n (&mono[0][0], 2 * chunkSize, &history[0][0]);

    const float step = 1.0f / (float) n;
    {
        const float level = s.v[sub_on] > 0.5f ? modValue[destForParam (sub_level)] : 0.0f;
        if (fresh) lastSub = level * level;
        if (level > 0 || lastSub > 0)
        {
            const bool toFilter = s.v[sub_filt] > 0.5f;
            float* l = toFilter ? wetL : dryL; float* r = toFilter ? wetR : dryR;
            const float inc = juce::jmin (0.45f, 440 * std::exp2 ((pitch + s.bendSemis + 12 * s.v[sub_oct] - 69) / 12) / (float) s.sampleRate);
            const int shape = (int) s.v[sub_shape];
            auto blep = [inc] (float p) { if (p < inc) { p /= inc; return p + p - p * p - 1; } if (p > 1 - inc) { p = (p - 1) / inc; return p * p + p + p + 1; } return 0.0f; };
            for (int i = 0; i < n; ++i)
            {
                const float p = subPhase; float y;
                if (shape == 0) y = std::sin (2 * pi * p);
                else if (shape == 1) y = lfoShapeValue (1, p);
                else if (shape == 2) y = 0.6f * (1 - 2 * p + blep (p));
                else y = 0.6f * ((p < 0.5f ? 1.0f : -1.0f) + blep (p) - blep (wrap (p + 0.5f)));
                y *= lastSub + (level * level - lastSub) * (float) (i + 1) * step;
                l[i] += y; r[i] += y;
                subPhase += inc; if (subPhase >= 1) subPhase -= 1;
            }
        }
        lastSub = level * level;
    }
    {
        const float level = s.v[noise_on] > 0.5f ? modValue[destForParam (noise_level)] : 0.0f;
        if (fresh) lastNoise = level * level;
        if (level > 0 || lastNoise > 0)
        {
            const bool toFilter = s.v[noise_filt] > 0.5f;
            float* l = toFilter ? wetL : dryL; float* r = toFilter ? wetR : dryR;
            const float c = modValue[destForParam (noise_color)];
            const float a = 1 - std::exp (-2 * pi * 60 * std::pow (400.0f, c) / (float) s.sampleRate), boost = std::pow (12.0f, 1 - c);
            for (int i = 0; i < n; ++i)
            {
                const float g = (lastNoise + (level * level - lastNoise) * (float) (i + 1) * step) * boost * 0.7f;
                noiseLow[0] += (rng.nextFloat() * 2 - 1 - noiseLow[0]) * a;
                noiseLow[1] += (rng.nextFloat() * 2 - 1 - noiseLow[1]) * a;
                l[i] += noiseLow[0] * g; r[i] += noiseLow[1] * g;
            }
        }
        lastNoise = level * level;
    }

    if (s.v[flt_on] > 0.5f) filter (s, n, wetL, wetR);
    fresh = false;

    const float loud = 0.32f * (0.35f + 0.65f * velocity);
    for (int i = 0; i < n; ++i)
    {
        if (dying) dieGain = juce::jmax (0.0f, dieGain - 1 / (0.004f * (float) s.sampleRate));
        const float g = amp[i] * dieGain * loud;
        left[i] += (wetL[i] + dryL[i]) * g; right[i] += (wetR[i] + dryR[i]) * g;
    }
    if (env[0].stage == 0 || dieGain <= 0) { active = held = sustained = false; }
}

//==============================================================================
void Engine::reset()
{
    for (auto& v : voices) v = Voice();
    newestVoice = &voices[0]; stackSize = 0; pedal = false; lastPitch = -1;
}

Voice& Engine::freeVoice()
{
    int sounding = 0;
    for (auto& v : voices) sounding += v.active && ! v.dying;
    if (sounding >= polyphony)
    {
        // Fade out the oldest released note, or the oldest note if every key is still down.
        Voice* victim = nullptr;
        for (auto& v : voices)
            if (v.active && ! v.dying && (victim == nullptr || std::make_pair (v.held, v.age) < std::make_pair (victim->held, victim->age))) victim = &v;
        victim->kill();
    }
    for (auto& v : voices) if (! v.active) return v;
    Voice* oldest = &voices[0];
    for (auto& v : voices) if (v.age < oldest->age) oldest = &v;
    *oldest = Voice();
    return *oldest;
}

void Engine::noteOn (int note, float velocity)
{
    const int mode = (int) shared.v[voice_mode];
    const auto from = lastPitch;
    // With the song stopped, a new phrase starts the motion from its beginning.
    if (! shared.playing && std::none_of (std::begin (voices), std::end (voices), [] (const Voice& v) { return v.active; }))
    {
        shared.motionCycles = 0; shared.motion = motionValue ((int) shared.v[mot_shape], 0);
    }
    if (mode == 0)
    {
        for (auto& v : voices) if (v.active && ! v.dying && v.note == note && (v.held || v.sustained)) v.release();
        auto& v = freeVoice();
        v.start (shared, note, velocity, from, true, random);
        v.age = ++clock; newestVoice = &v;
    }
    else
    {
        const bool overlapping = stackSize > 0;
        if (stackSize < 128) stack[stackSize++] = { note, velocity };
        Voice* v = nullptr;
        for (auto& x : voices) if (x.active && ! x.dying) { if (v == nullptr) v = &x; else x.kill(); }
        const float start = v != nullptr ? v->pitch : from;
        if (v == nullptr) v = &freeVoice();
        v->start (shared, note, velocity, mode == 2 && ! overlapping ? -1.0f : start, mode == 1 || ! overlapping, random);
        v->age = ++clock; newestVoice = v;
    }
    lastPitch = (float) note;
}

void Engine::noteOff (int note)
{
    if ((int) shared.v[voice_mode] != 0 && stackSize > 0)
    {
        const bool wasTop = stack[stackSize - 1].note == note;
        int k = 0;
        for (int i = 0; i < stackSize; ++i) if (stack[i].note != note) stack[k++] = stack[i];
        stackSize = k;
        if (stackSize > 0)
        {
            if (wasTop)
                for (auto& v : voices)
                    if (v.active && v.held && ! v.dying)
                    {
                        const auto& back = stack[stackSize - 1];
                        v.start (shared, back.note, back.velocity, v.pitch, false, random);
                        lastPitch = (float) back.note;
                    }
            return;
        }
        for (auto& v : voices) if (v.active && v.held) { if (pedal) { v.held = false; v.sustained = true; } else v.release(); }
        return;
    }
    for (auto& v : voices)
        if (v.active && v.held && v.note == note) { if (pedal) { v.held = false; v.sustained = true; } else v.release(); }
}

void Engine::midi (const juce::MidiMessage& m)
{
    if (m.isNoteOn()) noteOn (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff()) noteOff (m.getNoteNumber());
    else if (m.isPitchWheel()) shared.bendSemis = (float) (m.getPitchWheelValue() - 8192) / 8192 * shared.v[bend];
    else if (m.isControllerOfType (1)) shared.wheel = (float) m.getControllerValue() / 127;
    else if (m.isChannelPressure()) shared.pressure = (float) m.getChannelPressureValue() / 127;
    else if (m.isControllerOfType (64))
    {
        pedal = m.getControllerValue() >= 64;
        if (! pedal) for (auto& v : voices) if (v.active && v.sustained) v.release();
    }
    else if (m.isAllNotesOff()) { stackSize = 0; for (auto& v : voices) if (v.active) v.release(); }
    else if (m.isAllSoundOff()) { stackSize = 0; for (auto& v : voices) if (v.active) v.kill(); }
}

void Engine::render (float* left, float* right, int n)
{
    while (n > 0)
    {
        const int len = juce::jmin (n, chunkSize);
        // A short glide takes the click out of the jump at the end of each ramp.
        const float goal = motionValue ((int) shared.v[mot_shape], shared.motionCycles);
        shared.motion += (goal - shared.motion) * (1 - std::exp (-(float) len / (0.003f * (float) shared.sampleRate)));
        for (auto& v : voices) if (v.active) v.render (shared, len, left, right, random);
        for (int i = 0; i < numLfos; ++i) shared.lfoCycles[i] += shared.lfoInc[i] * len;
        shared.motionCycles += shared.motionInc * len;
        left += len; right += len; n -= len;
    }
}
}
