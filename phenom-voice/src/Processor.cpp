#include "Processor.h"

namespace pv
{
static float shapeValue (int shape, double cycles, int seed)
{
    const float p = (float) (cycles - std::floor (cycles));
    switch (shape)
    {
        case 0:  return std::sin (juce::MathConstants<float>::twoPi * p);
        case 1:  return p < 0.25f ? 4 * p : p < 0.75f ? 2 - 4 * p : 4 * p - 4;
        case 2:  return 1 - 2 * p;
        case 3:  return 2 * p - 1;
        case 4:  return p < 0.5f ? 1.0f : -1.0f;
        default: return juce::Random ((juce::int64) std::floor (cycles) * 7919 + seed * 104729).nextFloat() * 2 - 1;
    }
}

Processor::Processor()
    : AudioProcessor (BusesProperties().withInput ("Voice", juce::AudioChannelSet::stereo(), true).withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      Thread ("Phenom Voice tables"), state (*this, nullptr, "PhenomVoice", createLayout())
{
    for (int p = 0; p < numParams; ++p) { params[p] = state.getParameter (specs[p].id); raw[p] = state.getRawParameterValue (specs[p].id); }
    for (auto& x : liveMod) x = 0;
    for (auto& x : liveLfo) x = 0;
    for (auto& x : scope) x = 0;
    for (int k = 0; k < numLoops; ++k) { loopNote[k] = 0; wantClear[k] = wantUndo[k] = false; wantPress[k] = 0; state.addParameterListener (specs[lp (k, l1_rec)].id, this); }
    starter = Wavetable::starter(); looper.prepare (48000);
    link.onKey = [this] (int root, int scaleMask, int)
    {
        // Shown on the key and scale menus, so it is clear what is in use and it stays in the project.
        int which = scaleCustom; for (int i = 1; i < scaleCustom; ++i) if (noteMask (root, i, 0) == scaleMask) { which = i; break; }
        if (which == scaleCustom) for (int i = 0; i < 12; ++i) setValue (note0 + i, (float) (scaleMask >> i & 1));
        setValue (key, (float) root); setValue (scale, (float) which);
    };
    link.usePresets (*this, factoryPresets);
    // Inside Phenom Suite a synth can be sent here instead of a microphone. Then it is always heard, and there is no feedback to guard against.
    link.onCommand = [this, presets = link.onCommand] (const juce::String& c) { if (c == "wired" || c == "unwired") wired = c == "wired"; else presets (c); };
    startThread (Priority::normal); startTimerHz (15);
}
Processor::~Processor()
{
    stopTimer(); stopThread (10000);
    for (int k = 0; k < numLoops; ++k) state.removeParameterListener (specs[lp (k, l1_rec)].id, this);
}

void Processor::parameterChanged (const juce::String& id, float x)
{
    // Record buttons act when pressed, whether by mouse, a MIDI pad linked in the host, or automation.
    const int k = id[1] - '1'; const bool down = x > 0.5f; if (down && ! recDown[k]) ++wantPress[k]; recDown[k] = down;
}
void Processor::setValue (int p, float x) { params[p]->beginChangeGesture(); set (p, x); params[p]->endChangeGesture(); }

int Processor::addModulation (int source, int dest, float amount)
{
    int slot = -1;
    for (int i = numSlots; --i >= 0;)
    {
        const int p = mod1_src + i * slotStride, s = (int) value (p), d = (int) value (p + 1);
        if (s == source && d == dest) return i;
        if (s == 0 && d == 0) slot = i;
    }
    if (slot >= 0) { const int p = mod1_src + slot * slotStride; setValue (p + 2, amount); setValue (p, (float) source); setValue (p + 1, (float) dest); }
    return slot;
}

int Processor::mask() const { int own = 0; for (int i = 0; i < 12; ++i) if (value (note0 + i) > 0.5f) own |= 1 << i; return noteMask ((int) value (key), (int) value (scale), own); }
void Processor::toggleNote (int note)
{
    const int now = mask() ^ (1 << note); if (now == 0) return;
    for (int i = 0; i < 12; ++i) setValue (note0 + i, (float) (now >> i & 1));
    setValue (scale, (float) scaleCustom);
}

//==============================================================================
void Processor::run() { while (! threadShouldExit()) { buildTables(); wait (30); } }

void Processor::buildTables()
{
    const juce::ScopedLock bl (buildLock);
    for (int k = 0; k < numLoops; ++k)
    {
        auto& b = built[k]; auto& l = looper.loops[k]; const int version = l.version, style = (int) value (tab_style); const float from = value (lp (k, l1_from)), to = value (lp (k, l1_to));
        const bool changed = version != b.version; if (! changed && style == b.style && from == b.from && to == b.to) continue;
        if (changed)
        {
            b.audio.clear();
            { const juce::ScopedLock dl (dataLock); if (l.state == loopReady && l.length > 0) b.audio.assign (l.data.begin(), l.data.begin() + l.length); }
            b.track = b.audio.empty() ? VoiceTrack() : trackPitch (b.audio.data(), (int) b.audio.size(), looper.sr); loopNote[k] = b.track.note;
        }
        auto t = b.audio.empty() ? Wavetable::Ptr() : Wavetable::fromVoice ("Loop " + juce::String (k + 1), b.audio.data(), (int) b.audio.size(), looper.sr, b.track, from, to, style);
        b.version = version; b.style = style; b.from = from; b.to = to;
        if (t != nullptr) link.shareTable (k, "Loop " + juce::String (k + 1), t->source); else link.removeTable (k);      // for Phenom Tables
        { const juce::SpinLock::ScopedLockType tl (tableLock); std::swap (tables[k], t); }
        if (t != nullptr) retired.push_back ({ t, processed.load() });
    }
    // The audio thread has moved on from a replaced table once it has processed plenty since.
    const auto now = processed.load(); retired.erase (std::remove_if (retired.begin(), retired.end(), [now] (const Retired& r) { return now - r.at > 100000; }), retired.end());
}
Wavetable::Ptr Processor::currentTable() const
{
    const juce::SpinLock::ScopedLockType tl (tableLock); auto t = tables[(int) value (tab_src)]; return t != nullptr ? t : starter;
}

//==============================================================================
void Processor::prepareToPlay (double rate, int)
{
    const juce::ScopedLock dl (dataLock); const juce::SpinLock::ScopedLockType el (engineLock);
    looper.prepare (rate); live.prepare (rate); for (auto& c : loopChain) c.prepare (rate); vocoder.prepare (rate); synth.prepare (rate); effects.prepare (rate);
    if (measureState != 0) measureState = 0;
    heard.assign ((size_t) (3.3 * rate), 0.0f); fresh = true; follow = 0;
}

Settings Processor::voiceSettings (bool on, float shift) const
{
    const int held = synth.heldNote(); const double beats = divisionBeats[(int) v[chop_div]];
    Settings s { on ? v[pitch] : 0, on ? v[size] : 0, on ? v[robot] : 0, (float) (held >= 0 ? held : snapNote ((int) v[robot_note], mask())), on ? v[whisper] : 0, on ? v[ring] : 0, v[ring_hz], on ? v[drive] : 0, on ? v[crush] : 0,
                 v[flt_cut], v[flt_res], on ? v[chop] : 0, on ? (int) v[flt_type] : fltOff, on || std::abs (shift) > 0.001f, looper.beat() / beats, looper.beatsPerSample() / beats };
    s.pitch += shift; return s;
}

void Processor::chunk (const float* in, float* l, float* r, int n)
{
    const float sr = (float) looper.sr; auto ease = [&] (float seconds) { return 1 - std::exp (-(float) n / (seconds * sr)); };
    // Modulation: everything is worked out once per chunk.
    float offsets[numDests] {}; bool moved[numDests] {}; const float src[numSources] = { 0, lfoNow[0], lfoNow[1], follow, followHz, synth.env, synth.velocity, synth.wheel, synth.random };
    for (int i = 0; i < numSlots; ++i)
    {
        const int p = mod1_src + i * slotStride, s = (int) value (p), d = (int) value (p + 1); const float a = value (p + 2);
        if (s > 0 && d > 0 && a != 0) { offsets[d] += src[s] * a; moved[d] = true; }
    }
    for (int p = 0; p < numParams; ++p)
    {
        float goal = value (p); if (specs[p].kind != F) { v[p] = goal; continue; }
        const int d = destForParam (p); if (d > 0 && moved[d]) goal = fromNorm (specs[p], toNorm (specs[p], goal) + offsets[d]);
        v[p] = fresh ? goal : v[p] + (goal - v[p]) * 0.3f;
    }
    for (int i = 0; i < numLfos; ++i)
    {
        const int p = lfo1_shape + i * lfoStride;
        if (v[p + 2] > 0.5f) lfoAt[i] = looper.beat() / divisionBeats[(int) v[p + 3]]; else lfoAt[i] += v[p + 1] * n / sr;
        const float goal = shapeValue ((int) v[p], lfoAt[i], i); lfoNow[i] += (goal - lfoNow[i]) * ease (0.003f); liveLfo[i] = (float) (lfoAt[i] - std::floor (lfoAt[i]));
    }

    // The voice coming in now
    float changed[64]; const auto s = voiceSettings (v[chr_on] > 0.5f, 0); live.process (in, changed, n, s, false);
    const Looper::Settings rs { (int) v[rec_len], (int) v[rec_start], v[timing], v[rec_print] > 0.5f, Chain::changesPitch (s) ? live.latency() : 0 };
    looper.record (in, changed, n, rs);
    float vl[64], vr[64], sum[64]; const float hearGoal = wired || (v[hear] > 0.5f && ! howling) ? 1.0f : 0.0f, step = 1 / (0.01f * sr);
    for (int i = 0; i < n; ++i) { hearNow += juce::jlimit (-step, step, hearGoal - hearNow); vl[i] = vr[i] = changed[i] * hearNow; sum[i] = in[i]; }

    // The loops
    for (int k = 0; k < numLoops; ++k)
    {
        const float note = loopNote[k]; const int tune = (int) v[tune1 + k]; float shift = 0;
        if (tune > 0 && note > 0) { shift = std::fmod ((float) (tune - 1) - note, 12.0f); if (shift < -6) shift += 12; if (shift >= 6) shift -= 12; }
        const bool fx = v[lp (k, l1_fx)] > 0.5f && v[chr_on] > 0.5f, use = fx || shift != 0; const float ramp = 1 / (0.006f * sr);
        // Going in or out of the voice changer: fade down, switch, let it fill, fade up.
        if (use != chained[k] && duck[k] <= 0) { chained[k] = use; if (use) { loopChain[k].reset(); prime[k] = loopChain[k].latency() + 256; } }
        const float goal = use == chained[k] && prime[k] <= 0 ? 1.0f : 0.0f; if (prime[k] > 0) prime[k] -= n;
        float x[64]; looper.play (k, x, n, v[lp (k, l1_play)] > 0.5f, (int) v[lp (k, l1_way)], chained[k] ? loopChain[k].latency() : 0);
        for (int i = 0; i < n; ++i) sum[i] += x[i];
        if (chained[k]) { float y[64]; loopChain[k].process (x, y, n, voiceSettings (fx, shift), true); std::copy_n (y, n, x); }
        const float g = v[lp (k, l1_level)] * v[lp (k, l1_level)] * 1.5625f, a = (v[lp (k, l1_pan)] + 1) * juce::MathConstants<float>::pi / 4, gl = g * std::cos (a) * 1.41421f, gr = g * std::sin (a) * 1.41421f;
        for (int i = 0; i < n; ++i) { duck[k] = juce::jlimit (0.0f, 1.0f, duck[k] + (goal > duck[k] ? ramp : goal < duck[k] ? -ramp : 0)); vl[i] += x[i] * gl * duck[k]; vr[i] += x[i] * gr * duck[k]; }
    }
    { float top = 0; for (int i = 0; i < n; ++i) top = juce::jmax (top, std::abs (sum[i])); const float goal = juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (top) + 48) / 42); follow += (goal - follow) * ease (goal > follow ? 0.008f : 0.12f); }
    if (live.character.hz > 0) followHz += (juce::jlimit (-1.0f, 1.0f, std::log2 (live.character.hz / 200) / 1.6f) - followHz) * ease (0.03f);
    liveHz = live.character.hz;

    // The wavetable synth, and the voice speaking through it
    float sl[64] {}, sr2[64] {}; synth.render (sl, sr2, n, v, playing);
    const float m = v[vocode]; float wl[64], wr[64];
    if (m > 0.001f || vocodeNow > 0.001f) { float mono[64]; for (int i = 0; i < n; ++i) { mono[i] = (vl[i] + vr[i]) * 0.5f; wl[i] = sl[i]; wr[i] = sr2[i]; } vocoder.process (mono, wl, wr, n); }
    else { std::fill_n (wl, n, 0.0f); std::fill_n (wr, n, 0.0f); }
    for (int i = 0; i < n; ++i) { const float t = vocodeNow + (m - vocodeNow) * (float) (i + 1) / (float) n; l[i] = (vl[i] + sl[i]) * (1 - t) + wl[i] * t; r[i] = (vr[i] + sr2[i]) * (1 - t) + wr[i] * t; }
    vocodeNow = m;
    effects.process (l, r, n, bpm, [this] (int p) { return v[p]; });
    looper.advance (n); fresh = false;
}

void Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals; const int total = buffer.getNumSamples();
    link.process (midi, total);
    keyboard.processNextMidiBuffer (midi, 0, total, true);
    if (isNonRealtime()) buildTables();         // an export must not miss a table that is still being made
    const juce::SpinLock::ScopedTryLockType el (engineLock);
    if (! el.isLocked() || total == 0) { buffer.clear(); return; }
    if (resetWanted.exchange (false)) { synth.reset(); effects.reset(); vocoder.reset(); live.reset(); for (auto& c : loopChain) c.reset(); }

    bool rolling = false; double ppq = 0, bar = 4;
    if (auto* head = getPlayHead()) if (auto pos = head->getPosition())
    {
        if (auto b = pos->getBpm()) if (*b > 1) bpm = *b;
        if (auto sig = pos->getTimeSignature()) if (sig->numerator > 0 && sig->denominator > 0) bar = sig->numerator * 4.0 / sig->denominator;
        if (pos->getIsPlaying()) if (auto q = pos->getPpqPosition()) { ppq = *q; rolling = true; }
    }
    hostPlaying = rolling; looper.clock (rolling, ppq, bpm, bar);
    for (int k = 0; k < numLoops; ++k)
    {
        for (int c = wantPress[k].exchange (0); c > 0; --c) looper.press (k);
        if (wantUndo[k].exchange (false)) looper.undoLayer (k);
        if (wantClear[k].exchange (false)) looper.clear (k);
    }
    {
        const juce::SpinLock::ScopedTryLockType tl (tableLock);
        if (tl.isLocked()) { auto* t = tables[(int) value (tab_src)].get(); playing = t != nullptr ? t : starter.get(); }
    }

    const int channels = getTotalNumInputChannels(), from = (int) value (in_from); const float gainGoal = juce::Decibels::decibelsToGain (value (in_gain));
    const float* a = channels > 0 ? buffer.getReadPointer (0) : nullptr; const float* b = channels > 1 ? buffer.getReadPointer (1) : a;
    if (measureState == 1) { heardAt = 0; measureState = 2; }
    auto event = midi.cbegin(); float top = 0; const int allowed = value (in_key) > 0.5f ? mask() : 0xfff;
    for (int start = 0; start < total; start += 64)
    {
        const int n = juce::jmin (64, total - start); float in[64] {}, l[64], r[64]; float e0 = 0, e1 = 0, loud = 0;
        if (a != nullptr) for (int i = 0; i < n; ++i) { e0 += a[start + i] * a[start + i]; e1 += b[start + i] * b[start + i]; }
        energy[0] += (e0 / (float) n - energy[0]) * 0.02f; energy[1] += (e1 / (float) n - energy[1]) * 0.02f;
        // Auto: a mic plugged into one side comes through at full level, and a stereo pair is averaged.
        const float hi = juce::jmax (energy[0], energy[1]), lo = juce::jmin (energy[0], energy[1]), both = hi > 1.0e-10f ? 1 / (1 + std::sqrt (lo / hi)) : 0.5f, w0 = from == 0 ? both : from == 1 ? 1.0f : 0.0f, w1 = from == 0 ? both : from == 2 ? 1.0f : 0.0f;
        if (a != nullptr) for (int i = 0; i < n; ++i) { gainNow += (gainGoal - gainNow) * 0.002f; const float x = (a[start + i] * w0 + b[start + i] * w1) * gainNow; in[i] = std::isfinite (x) ? juce::jlimit (-4.0f, 4.0f, x) : 0.0f; loud = juce::jmax (loud, std::abs (in[i])); }
        top = juce::jmax (top, loud); scopeMax = juce::jmax (scopeMax, loud); scopeCount += n;
        if (scopeCount > (int) (looper.sr / 60)) { const int s = scopeAt; scope[s] = scopeMax; scopeAt = (s + 1) % scopeSize; scopeMax = 0; scopeCount = 0; }

        // Feedback is a loud, steady tone that never lets up. If one appears while you hear yourself, stop monitoring.
        float power = 0; for (int i = 0; i < n; ++i) power += in[i] * in[i]; power /= (float) n; tone += (power - tone) * 0.02f;
        if (! wired && hearNow > 0.5f && tone > 0.04f && loud * loud < tone * 3.2f) { toneFor += n; if (toneFor > (int) looper.sr) { howling = true; toneFor = 0; } } else toneFor = juce::jmax (0, toneFor - 4 * n);

        while (event != midi.cend() && (*event).samplePosition < start + n) { const auto m = (*event).getMessage(); synth.midi (m, v, m.getChannel() == phenom::Link::channel && link.active() ? 0xfff : allowed); ++event; }     // a song's borrowed chords stay as written
        if (measureState == 2)
        {
            // Six short clicks, half a second apart, with everything else silent.
            const int gap = (int) (0.5 * looper.sr), lead = (int) (0.2 * looper.sr);
            for (int i = 0; i < n; ++i)
            {
                float y = 0; const int t = heardAt - lead;
                if (heardAt < (int) heard.size()) { heard[(size_t) heardAt++] = in[i]; if (t >= 0 && t < gap * 6 && t % gap < (int) (0.004 * looper.sr)) y = 0.7f * std::sin (6.2832f * 1800 * (float) (t % gap) / (float) looper.sr); }
                l[i] = r[i] = y;
            }
            if (heardAt >= (int) heard.size()) measureState = 3;
        }
        else chunk (in, l, r, n);
        std::copy_n (l, n, buffer.getWritePointer (0, start)); if (buffer.getNumChannels() > 1) std::copy_n (r, n, buffer.getWritePointer (1, start));
    }
    // One bad sample must never reach the host or get stuck in the effects.
    if (! std::isfinite (buffer.getSample (0, total - 1))) { buffer.clear(); synth.reset(); effects.reset(); vocoder.reset(); live.reset(); for (auto& c : loopChain) c.reset(); fresh = true; }
    processed += total; for (int d = 1; d < numDests; ++d) liveMod[d] = v[destParams[d]];
    livePlace = synth.place; inPeak = juce::jmax (inPeak.load(), top); peak = juce::jmax (peak.load(), buffer.getMagnitude (0, total));
}

//==============================================================================
void Processor::timerCallback()
{
    if (howling && value (hear) > 0.5f) { setValue (hear, 0); say ("Feedback stopped. Use headphones, then turn Hear yourself back on."); }
    else if (howling) howling = false;
    if (measureState == 3) { finishMeasuring(); measureState = 0; }
}
void Processor::finishMeasuring()
{
    const double sr = looper.sr; const int gap = (int) (0.5 * sr), lead = (int) (0.2 * sr); std::vector<double> times;
    for (int c = 0; c < 6; ++c)
    {
        const int at = lead + c * gap; float most = 0, noise = 0;
        for (int i = 0; i < (int) (0.45 * sr) && at + i < (int) heard.size(); ++i) most = juce::jmax (most, std::abs (heard[(size_t) (at + i)]));
        for (int i = 0; i < (int) (0.04 * sr); ++i) noise = juce::jmax (noise, std::abs (heard[(size_t) (at - i - 1)]));
        if (most < 0.002f || most < noise * 4) continue;
        for (int i = 0; i < gap; ++i) if (std::abs (heard[(size_t) (at + i)]) > most * 0.35f) { times.push_back (i / sr); break; }
    }
    std::sort (times.begin(), times.end()); const double mid = times.empty() ? 0 : times[times.size() / 2]; int agree = 0; for (double t : times) agree += std::abs (t - mid) < 0.003;
    if (agree >= 4) { setValue (timing, (float) mid); say ("Your recordings arrive " + juce::String (juce::roundToInt (mid * 1000)) + " ms late. Loops now correct for that."); }
    else say ("The mic didn't hear the clicks. Hold it near the speaker or headphones and try again.");
}

bool Processor::importLoop (int k, const juce::File& file, juce::String& error)
{
    juce::AudioFormatManager formats; formats.registerBasicFormats(); std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr || reader->lengthInSamples < 2000) { error = "That file could not be read as audio."; return false; }
    const int n = (int) std::min<juce::int64> (reader->lengthInSamples, (juce::int64) (40 * reader->sampleRate)); juce::AudioBuffer<float> b (juce::jmin (2, (int) reader->numChannels), n); reader->read (&b, 0, n, 0, true, true);
    if (b.getNumChannels() == 2) { b.addFrom (0, 0, b, 1, 0, n); b.applyGain (0.5f); }
    const float most = b.getMagnitude (0, 0, n); if (most < 1.0e-4f) { error = "That file is silent."; return false; }
    if (most < 0.3f || most > 1) b.applyGain (0, 0, n, 0.7f / most);
    {
        const juce::ScopedLock dl (dataLock); const double ratio = reader->sampleRate / looper.sr; const int size = juce::jmin (looper.maxLength, (int) (n / ratio) - 2); std::vector<float> d ((size_t) size);
        juce::LagrangeInterpolator interp; interp.process (ratio, b.getReadPointer (0), d.data(), size);
        const int f = juce::jmin (200, size / 4); for (int i = 0; i < f; ++i) { d[(size_t) i] *= (float) i / (float) f; d[(size_t) (size - 1 - i)] *= (float) i / (float) f; }
        const juce::SpinLock::ScopedLockType el (engineLock); auto& l = looper.loops[k]; l.clear(); std::copy (d.begin(), d.end(), l.data.begin()); l.len = size; l.length = l.written = size; l.state = loopReady; ++l.version;
    }
    setValue (lp (k, l1_from), 0); setValue (lp (k, l1_to), 1); setValue (lp (k, l1_play), 1); return true;
}
bool Processor::exportLoop (int k, const juce::File& file)
{
    const juce::ScopedLock dl (dataLock); auto& l = looper.loops[k]; if (l.state != loopReady || l.length < 8) return false;
    file.getParentDirectory().createDirectory(); file.deleteFile(); float* data[1] = { l.data.data() }; juce::AudioBuffer<float> b (data, 1, l.length);
    auto* stream = new juce::FileOutputStream (file); if (! stream->openedOk()) { delete stream; return false; }
    std::unique_ptr<juce::AudioFormatWriter> w (juce::WavAudioFormat().createWriterFor (stream, looper.sr, 1, 24, {}, 0)); if (w == nullptr) { delete stream; return false; }
    return w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}

//==============================================================================
bool Processor::isSound (int p) { return p > tune4 ? false : p >= chr_on && p < key && p != tab_src && p != master && p != syn_hold && p != bend; }

std::unique_ptr<juce::XmlElement> Processor::toXml (bool everything)
{
    auto xml = std::make_unique<juce::XmlElement> ("PhenomVoice"); xml->setAttribute ("version", 1); xml->setAttribute ("preset", presetName);
    auto* list = xml->createNewChildElement ("Params");
    for (int p = 0; p < numParams; ++p) if ((everything || isSound (p)) && ! juce::String (specs[p].id).endsWith ("_rec")) list->setAttribute (specs[p].id, (double) value (p));
    if (! everything) return xml;
    const juce::ScopedLock dl (dataLock);
    for (int k = 0; k < numLoops; ++k)
    {
        // Loops travel inside the project. The encoded copy is kept, because hosts ask for the state often.
        auto& l = looper.loops[k]; if (l.state != loopReady || l.length < 8) continue; const int version = l.version;
        if (saved[k].version != version)
        {
            juce::MemoryBlock block; juce::AudioBuffer<float> b (1, l.length); b.copyFrom (0, 0, l.data.data(), l.length); const float most = b.getMagnitude (0, l.length), scaleBy = most > 0.99f ? 0.99f / most : 1.0f; b.applyGain (scaleBy);
            { std::unique_ptr<juce::AudioFormatWriter> w (juce::FlacAudioFormat().createWriterFor (new juce::MemoryOutputStream (block, false), juce::roundToInt (looper.sr), 1, 24, {}, 3)); if (w != nullptr) w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples()); }
            saved[k].text = juce::String (1 / scaleBy, 6) + "|" + juce::Base64::toBase64 (block.getData(), block.getSize()); saved[k].version = version;
        }
        auto* e = xml->createNewChildElement ("Loop"); e->setAttribute ("index", k); e->setAttribute ("len", l.len); e->setAttribute ("beats", l.beats); e->setAttribute ("anchor", l.anchor); e->setAttribute ("rate", looper.sr); e->addTextElement (saved[k].text);
    }
    return xml;
}

void Processor::fromXml (const juce::XmlElement& xml, bool everything)
{
    if (! xml.hasTagName ("PhenomVoice")) return;
    presetName = xml.getStringAttribute ("preset", "Clean Voice");
    if (const auto* list = xml.getChildByName ("Params"))
        for (int p = 0; p < numParams; ++p) if ((everything || isSound (p)) && ! juce::String (specs[p].id).endsWith ("_rec")) set (p, (float) list->getDoubleAttribute (specs[p].id, specs[p].def));
    if (! everything) return;
    struct In { std::vector<float> d; double len = 0, beats = 0, anchor = 0; } in[numLoops];
    const juce::ScopedLock dl (dataLock);
    for (auto* e : xml.getChildWithTagNameIterator ("Loop"))
    {
        const int k = e->getIntAttribute ("index", -1); const auto text = e->getAllSubText(); juce::MemoryOutputStream data;
        if (! juce::isPositiveAndBelow (k, numLoops) || ! juce::Base64::convertFromBase64 (data, text.fromFirstOccurrenceOf ("|", false, false))) continue;
        std::unique_ptr<juce::AudioFormatReader> r (juce::FlacAudioFormat().createReaderFor (new juce::MemoryInputStream (data.getData(), data.getDataSize(), false), true));
        if (r == nullptr || r->lengthInSamples < 64 || r->lengthInSamples > 96000 * 41) continue;
        const int n = (int) r->lengthInSamples; juce::AudioBuffer<float> b (1, n); r->read (&b, 0, n, 0, true, false); b.applyGain (juce::jlimit (1.0f, 100.0f, text.upToFirstOccurrenceOf ("|", false, false).getFloatValue()));
        const double rate = e->getDoubleAttribute ("rate", r->sampleRate), len = juce::jlimit (n - 1.0, n + 1.0, e->getDoubleAttribute ("len", n)), ratio = rate / looper.sr; auto& x = in[k];
        x.len = juce::jmin ((double) looper.maxLength, len / ratio); x.beats = juce::jmax (0.0, e->getDoubleAttribute ("beats")); x.anchor = e->getDoubleAttribute ("anchor"); x.d.resize ((size_t) std::round (x.len));
        for (size_t i = 0; i < x.d.size(); ++i) { const double at = (double) i * ratio; const int q = (int) at; const float t = (float) (at - q); x.d[i] = b.getSample (0, q % n) * (1 - t) + b.getSample (0, (q + 1) % n) * t; }
    }
    const juce::SpinLock::ScopedLockType el (engineLock);
    for (int k = 0; k < numLoops; ++k)
    {
        auto& l = looper.loops[k]; auto& x = in[k]; l.clear(); if (x.d.empty()) continue;
        std::copy (x.d.begin(), x.d.end(), l.data.begin()); l.len = x.len; l.beats = x.beats; l.anchor = x.anchor; l.length = l.written = (int) x.d.size(); l.state = loopReady; ++l.version;
    }
}

void Processor::getStateInformation (juce::MemoryBlock& out) { auto x = toXml (true); link.save (*x); copyXmlToBinary (*x, out); }
void Processor::setStateInformation (const void* data, int bytes) { if (auto xml = getXmlFromBinary (data, bytes)) { fromXml (*xml, true); if (xml->hasTagName ("PhenomVoice")) link.load (*xml); } }

juce::File Processor::presetFolder() { return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Phenom Voice Presets"); }
juce::File Processor::exportFolder() { return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Phenom Voice Recordings"); }
juce::Array<juce::File> Processor::savedPresets() { auto f = presetFolder().findChildFiles (juce::File::findFiles, true, "*.phenomvoice"); f.sort(); return f; }
bool Processor::savePreset (const juce::File& f) { presetName = f.getFileNameWithoutExtension(); f.getParentDirectory().createDirectory(); return toXml (false)->writeTo (f); }
bool Processor::loadPreset (const juce::File& f)
{
    auto xml = juce::parseXML (f); if (xml == nullptr || ! xml->hasTagName ("PhenomVoice")) return false;
    fromXml (*xml, false); presetName = f.getFileNameWithoutExtension(); return true;
}
void Processor::loadFactoryPreset (int index)
{
    for (int p = 0; p < numParams; ++p) if (isSound (p)) set (p, specs[p].def);
    applySettings (factoryPresets[(size_t) index].settings); presetName = factoryPresets[(size_t) index].name;
}

// Settings are "param=value" and "source>param=amount" pairs. Choices may be given by name.
void Processor::applySettings (const juce::String& text)
{
    int slot = 0;
    for (auto item : juce::StringArray::fromTokens (text, ",", ""))
    {
        const auto name = item.upToFirstOccurrenceOf ("=", false, false).trim(), val = item.fromFirstOccurrenceOf ("=", false, false).trim(); if (name.isEmpty()) continue;
        if (name.containsChar ('>'))
        {
            const auto from = name.upToFirstOccurrenceOf (">", false, false); int src = 0; for (int i = 1; i < numSources; ++i) if (from == sourceIds[i]) src = i;
            const int to = findParam (name.fromFirstOccurrenceOf (">", false, false)), dst = to >= 0 ? destForParam (to) : 0; if (src == 0 || dst == 0 || slot >= numSlots) { ++badSettings; continue; }
            const int p = mod1_src + slot++ * slotStride; set (p, (float) src); set (p + 1, (float) dst); set (p + 2, val.getFloatValue()); continue;
        }
        const int p = findParam (name); float x = val.getFloatValue(); if (p >= 0 && specs[p].kind == C && ! val.containsOnly ("0123456789")) x = (float) choicesFor (p).indexOf (val, true);
        if (p < 0 || ! isSound (p) || x < specs[p].lo - 0.001f || (specs[p].kind != C && x > specs[p].hi + 0.001f)) { ++badSettings; continue; }
        set (p, x);
    }
}
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new pv::Processor(); }
