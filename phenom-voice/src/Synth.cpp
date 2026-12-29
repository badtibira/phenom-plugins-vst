#include "Synth.h"

namespace pv
{
static constexpr float pi = juce::MathConstants<float>::pi;
static inline float cubic (const float* d, float x) { const int i = (int) x; const float t = x - (float) i, a = d[i - 1], b = d[i], c = d[i + 1], e = d[i + 2]; return b + 0.5f * t * (c - a + t * (2 * a - 5 * b + 4 * c - e + t * (3 * (b - c) + e - a))); }

void Synth::reset() { for (auto& x : voices) x = Voice(); stackSize = 0; pedal = false; lastPitch = -1; bendSt = 0; env = 0; place = -1; newest = 0; }
void Synth::releaseAll() { stackSize = 0; for (auto& x : voices) { x.held = false; if (x.stage) x.stage = 3; } }

void Synth::start (Voice& x, int note, int snapped, float vel, float from)
{
    const bool fresh = x.stage == 0; x.note = note; x.snapped = snapped; x.held = true; x.vel = vel; x.age = ++clock; x.pitch = from >= 0 ? from : (float) snapped; x.stage = 1; x.time = 0; x.pos = fresh ? -1.0f : x.pos;
    if (fresh) { x.env = 0; x.sub = 0; for (auto& p : x.phase) p = rng.nextFloat(); juce::zeromem (x.z, sizeof (x.z)); x.gain = -1; }
    newest = (int) (&x - voices); velocity = vel; random = rng.nextFloat() * 2 - 1;
}
void Synth::noteOn (int note, int snapped, float vel, const float* v)
{
    if (v[syn_hold] > 0.5f)     // with Hold on, pressing a sounding key again stops it
    {
        bool stopped = false; for (auto& x : voices) if (x.stage && x.stage != 3 && x.note == note) { x.stage = 3; x.held = false; stopped = true; }
        if (stopped) { int k = 0; for (int i = 0; i < stackSize; ++i) if (stack[i].note != note) stack[k++] = stack[i]; stackSize = k; return; }
    }
    const float from = v[syn_glide] > 0.001f ? lastPitch : -1.0f; if (stackSize < 128) stack[stackSize++] = { note, snapped, vel };
    Voice* use = nullptr;
    if (v[syn_mono] > 0.5f)
    {
        if (v[syn_hold] > 0.5f && stackSize > 1) { stack[0] = stack[stackSize - 1]; stackSize = 1; }
        for (auto& x : voices) if (x.stage) { if (use == nullptr || x.age > use->age) use = &x; }
        for (auto& x : voices) if (x.stage && &x != use) x.stage = 3;
        if (use == nullptr) use = &voices[0]; const float was = use->pitch; const bool on = use->stage != 0;
        start (*use, note, snapped, vel, from >= 0 ? (on ? was : from) : -1.0f);
    }
    else
    {
        for (auto& x : voices) if (x.stage && x.note == note && x.stage != 3) { x.stage = 3; x.held = false; }
        for (auto& x : voices) if (x.stage == 0) { use = &x; break; }
        if (use == nullptr) { use = &voices[0]; for (auto& x : voices) if (std::make_pair (x.stage != 3, x.age) < std::make_pair (use->stage != 3, use->age)) use = &x; }
        start (*use, note, snapped, vel, from);
    }
    lastPitch = (float) snapped;
}
void Synth::noteOff (int note, const float* v)
{
    if (v[syn_hold] > 0.5f) return;
    const bool top = stackSize > 0 && stack[stackSize - 1].note == note; int k = 0; for (int i = 0; i < stackSize; ++i) if (stack[i].note != note) stack[k++] = stack[i]; stackSize = k;
    if (v[syn_mono] > 0.5f && stackSize > 0)
    {
        if (top) for (auto& x : voices) if (x.stage && x.stage != 3) { const auto& b = stack[stackSize - 1]; x.note = b.note; x.snapped = b.snapped; lastPitch = (float) b.snapped; if (v[syn_glide] <= 0.001f) x.pitch = (float) b.snapped; }
        return;
    }
    for (auto& x : voices) if (x.note == note && x.held) { x.held = false; if (! pedal && x.stage) x.stage = 3; }
}
void Synth::midi (const juce::MidiMessage& m, const float* v, int mask)
{
    if (m.isNoteOn()) noteOn (m.getNoteNumber(), snapNote (m.getNoteNumber(), mask), m.getFloatVelocity(), v);
    else if (m.isNoteOff()) noteOff (m.getNoteNumber(), v);
    else if (m.isPitchWheel()) bendSt = (float) (m.getPitchWheelValue() - 8192) / 8192 * v[bend];
    else if (m.isControllerOfType (1)) wheel = (float) m.getControllerValue() / 127;
    else if (m.isControllerOfType (64)) { pedal = m.getControllerValue() >= 64; if (! pedal && v[syn_hold] < 0.5f) for (auto& x : voices) if (x.stage && ! x.held) x.stage = 3; }
    else if (m.isAllNotesOff() || m.isAllSoundOff()) { if (v[syn_hold] < 0.5f || m.isAllSoundOff()) releaseAll(); }
}

void Synth::render (float* outL, float* outR, int n, const float* v, const Wavetable* table)
{
    const bool hold = v[syn_hold] > 0.5f; if (wasHold && ! hold) releaseAll(); wasHold = hold;
    const float fs = (float) sr, attack = 1 / juce::jmax (1.0f, v[syn_a] * fs + 0.002f * fs), decay = 1 - std::exp (-5 / (v[syn_d] * fs)), rel = 1 - std::exp (-5 / (v[syn_r] * fs));
    const float g1 = std::tan (pi * juce::jmin (v[syn_cut], fs * 0.42f) / fs), k = 2 - 1.9f * std::sqrt (v[syn_res]); if (lastG <= 0) lastG = g1;
    const bool filter = v[syn_cut] < 19000; const int uni = juce::jlimit (1, 9, (int) v[syn_uni]), move = (int) v[tab_move]; const float step = 1 / (float) n;
    if (table != nullptr) for (auto& x : voices)
    {
        if (x.stage == 0) continue;
        const float target = (float) x.snapped; x.pitch = v[syn_glide] > 0.001f ? x.pitch + (target - x.pitch) * (1 - std::exp (-4 * (float) n / (v[syn_glide] * fs))) : target;
        const float base = v[tab_pos], span = 1 - base; const double cycle = x.time * v[tab_speed] / juce::jmax (0.02, table->seconds * juce::jmax (0.05f, span)); float pos = base;
        if (move == moveSpeak) pos = base + span * (float) juce::jmin (1.0, cycle); else if (move == moveLoop) pos = base + span * (float) (cycle - std::floor (cycle)); else if (move == moveBackForth) { const double c = cycle / 2 - std::floor (cycle / 2); pos = base + span * (float) (c < 0.5 ? 2 * c : 2 - 2 * c); }
        const bool wrapped = x.pos >= 0 && move == moveLoop && pos < x.pos - 0.3f; const float from = x.pos < 0 || wrapped ? pos : x.pos; x.pos = pos; x.time += n / sr;
        const float semis = x.pitch + bendSt + 12 * v[syn_oct], cps = juce::jmin (0.45f, 440 * std::exp2 ((semis - 69) / 12) / fs); const auto& level = table->levelFor (cps * 1.02f);
        const float *w0[64], *w1[64]; float mix[64], l[64] {}, r[64] {};
        for (int i = 0; i < n; ++i) { const float f = (from + (pos - from) * (float) (i + 1) * step) * (float) (table->numFrames - 1); const int q = juce::jlimit (0, table->numFrames - 1, (int) f); w0[i] = level.frame (q); w1[i] = level.frame (juce::jmin (q + 1, table->numFrames - 1)); mix[i] = f - (float) q; }
        const float size = (float) level.size, det = v[syn_det], norm = 1 / std::sqrt ((float) uni);
        for (int u = 0; u < uni; ++u)
        {
            const float s = uni == 1 ? 0.0f : 2 * (float) u / (float) (uni - 1) - 1, inc = cps * std::exp2 (s * det * det / 12), pan = (u & 1 ? -s : s) * 0.8f; const float gl = norm * std::cos ((pan + 1) * pi / 4) * 1.41421f, gr = norm * std::sin ((pan + 1) * pi / 4) * 1.41421f; float p = x.phase[u];
            for (int i = 0; i < n; ++i) { const float a = cubic (w0[i], p * size), y = a + (cubic (w1[i], p * size) - a) * mix[i]; l[i] += y * gl; r[i] += y * gr; p += inc; if (p >= 1) p -= 1; } x.phase[u] = p;
        }
        if (v[syn_sub] > 0.001f) for (int i = 0; i < n; ++i) { const float y = std::sin (2 * pi * x.sub) * v[syn_sub] * 0.7f; x.sub += cps * 0.5f; if (x.sub >= 1) x.sub -= 1; l[i] += y; r[i] += y; }
        const bool spoken = (move == moveSpeak || move == moveLoop) && ! table->loudness.empty(); const float where = pos * (float) (table->numFrames - 1); const int near = (int) where;
        const float word = spoken ? table->loudness[(size_t) near] + (table->loudness[(size_t) juce::jmin (near + 1, table->numFrames - 1)] - table->loudness[(size_t) near]) * (where - (float) near) : 1.0f;
        const float loud = word * v[syn_level] * v[syn_level] * 0.75f * (0.4f + 0.6f * x.vel); if (x.gain < 0) x.gain = loud; const float loud0 = x.gain; x.gain = loud;
        float* ch[2] = { l, r };
        for (int i = 0; i < n; ++i)
        {
            const float t = (float) (i + 1) * step;
            if (x.stage == 1) { x.env += attack; if (x.env >= 1) { x.env = 1; x.stage = 2; } } else if (x.stage == 2) x.env += (v[syn_s] - x.env) * decay; else if (x.stage == 3) x.env -= x.env * rel;
            const float e = x.env * (loud0 + (loud - loud0) * t), g = lastG + (g1 - lastG) * t;
            for (int c = 0; c < 2; ++c)
            {
                float y = ch[c][i];
                if (filter) for (int s = 0; s < 2; ++s) { float* z = x.z[c] + s * 2; const float q = s ? 1.4f : k, hp = (y - (q + g) * z[0] - z[1]) / (1 + g * (g + q)), bp = g * hp + z[0], lo = g * bp + z[1]; z[0] = juce::jlimit (-4.0f, 4.0f, g * hp + bp); z[1] = juce::jlimit (-4.0f, 4.0f, g * bp + lo); y = lo; }
                (c ? outR : outL)[i] += y * e;
            }
        }
        if (x.stage == 3 && x.env < 1.0e-4f) { x.stage = 0; x.held = false; }
    }
    lastG = g1; const auto& x = voices[newest]; env = x.stage ? x.env : 0; place = x.stage ? x.pos : -1;
}
}
