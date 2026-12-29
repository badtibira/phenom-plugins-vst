#include "Looper.h"

namespace pv
{
static double wrap (double x, double n) { x -= std::floor (x / n) * n; return x < n ? x : 0; }

float Loop::read (double p) const
{
    const int n = length; if (n < 8) return 0;
    const int i = (int) p; const float t = (float) (p - i);
    auto s = [&] (int k) { return data[(size_t) (k < 0 ? k + n : k >= n ? k - n : k)]; };
    if (i >= n) return s (i - n);
    const float a = s (i - 1), b = s (i), c = s (i + 1), e = s (i + 2);
    return b + 0.5f * t * (c - a + t * (2 * a - 5 * b + 4 * c - e + t * (3 * (b - c) + e - a)));
}
void Loop::clear()
{
    state = loopEmpty; layering = canUndo = false; length = written = 0; len = beats = freeAt = 0; at = -1; gain = 0; fade = tail = layerCount = 0; layerGain = 0; place = 0; ++version;
}

void Looper::prepare (double rate)
{
    maxLength = (int) (40 * juce::jmin (rate, 96000.0));
    if (std::abs (rate - sr) > 1 || (int) loops[0].data.size() != maxLength)
        for (auto& l : loops)
        {
            // Loops recorded at another sample rate are converted, so they keep their pitch.
            std::vector<float> d ((size_t) maxLength, 0.0f); const double ratio = sr / rate; const double len = juce::jmin ((double) maxLength, l.len / ratio); const int n = (int) std::round (len);
            if (l.state == loopReady && ! l.data.empty()) for (int i = 0; i < n; ++i) d[(size_t) i] = l.read (wrap (i * ratio, juce::jmax (1.0, l.len)));
            l.data = std::move (d); l.undo.assign ((size_t) maxLength, 0.0f); l.canUndo = false;
            if (l.state == loopReady) { l.len = len; l.length = l.written = n; l.freeAt = 0; ++l.version; } else l.clear();
            l.at = -1; l.tail = 0; l.layering = false; l.layerGain = 0;
        }
    sr = rate; for (auto& h : history) h.assign (historySize, 0.0f); now = historySize; level = 0;
}

bool Looper::sounding() const { for (auto& l : loops) if (l.state != loopEmpty && l.state != loopWaiting) return true; return false; }

void Looper::clock (bool hostPlaying, double ppq, double bpm, double beatsPerBar)
{
    bps = bpm / 60 / sr; bar = juce::jmax (1.0, beatsPerBar);
    if (hostPlaying)
    {
        if (! playing) offset = 0;      // starting the song puts every loop back in line with it
        double want = ppq + offset;
        if (playing && std::abs (want - run) > 0.02)
        {
            // The song jumped. By whole bars, as when a pattern repeats, long loops carry on; otherwise follow the song.
            const double bars = std::round ((run - ppq) / bar) * bar; if (std::abs (ppq + bars - run) < 0.02) { offset = bars; want = ppq + offset; }
        }
        run = playing && std::abs (want - run) < 0.02 ? run + (want - run) * 0.2 : want;
    }
    playing = hostPlaying;
}

void Looper::press (int i)
{
    auto& l = loops[i];
    switch (l.state.load())
    {
        case loopEmpty:   if (l.tail == 0) { l.state = loopWaiting; l.written = 0; } break;
        case loopWaiting: l.state = loopEmpty; break;
        case loopRecording:
        {
            const double inBar = bar / bps;
            if (l.recT - l.lag < (int) (0.1 * sr)) break;                                       // an accidental double press
            if (l.beats > 0) { const double bars = juce::jmax (1.0, std::ceil (((double) l.recT + juce::jmax (0, -l.lag)) / inBar - 0.02)); if (bars * inBar < l.target) { l.target = bars * inBar; l.beats = bars * bar; } }
            else l.target = (double) l.recT + juce::jmax (0, -l.lag);
            break;
        }
        case loopReady: if (l.layering) l.layering = false; else if (l.seenWay == wayForward && l.tail == 0 && l.layerGain <= 0) { l.layering = true; l.layerCount = 0; l.layerLast = -1; l.canUndo = false; l.layerLag = -1; } break;
        default: break;
    }
}

void Looper::undoLayer (int i)      // a second undo brings the layer back
{
    auto& l = loops[i]; if (! l.canUndo || l.layering || l.layerGain > 0) return;
    const int n = l.length; for (int k = 0, at = l.layerFrom; k < l.layerCount; ++k, at = at + 1 >= n ? 0 : at + 1) std::swap (l.data[(size_t) at], l.undo[(size_t) at]);
    ++l.version;
}

void Looper::write (Loop& l, int index, float x)
{
    if (index < -Loop::seam) return;
    if (index < 0) { l.pre[index + Loop::seam] = x; return; }
    if (index < maxLength) { l.data[(size_t) index] = x; l.written = index + 1; }
}

void Looper::begin (Loop& l, int sample, const Settings& s)
{
    const bool voice = s.startChoice == startVoice; const int early = voice ? (int) (0.05 * sr) : 0;
    l.print = s.print; l.lag = voice ? -early : juce::roundToInt (s.timing * sr) + (s.print ? s.printLatency : 0);
    const double here = run + sample * bps - early * bps; const int bars = loopBars[s.lengthChoice];
    if (! playing && ! sounding()) { run = -(double) sample * bps; offset = 0; l.anchor = -early * bps; } else l.anchor = here;
    l.beats = bars * bar; l.target = bars > 0 ? l.beats / bps : (double) maxLength;
    if (l.target > maxLength) { l.target = maxLength; l.beats = 0; }
    l.recT = 0; l.len = 0; l.length = 0; l.written = 0; l.canUndo = false; l.layering = false; l.at = -1; l.gain = 0; l.state = loopRecording;
    // Anything the loop needs from before this moment comes from the history.
    const auto& h = history[l.print ? 1 : 0]; std::fill_n (l.pre, Loop::seam, 0.0f);
    for (int t = l.lag - Loop::seam; t < 0; ++t) write (l, t - l.lag, h[(size_t) ((now + sample + t) & (historySize - 1))]);
}

void Looper::finish (Loop& l)
{
    const int n = l.length;
    if (n > Loop::seam * 4) for (int i = 0; i < Loop::seam; ++i) { const float w = (float) (i + 1) / Loop::seam; auto& x = l.data[(size_t) (n - Loop::seam + i)]; x += (l.pre[i] - x) * w; }
    l.tail = 0; ++l.version;
}

void Looper::record (const float* clean, const float* changed, int n, const Settings& s)
{
    const float* src[2] = { clean, changed };
    for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) history[c][(size_t) ((now + i) & (historySize - 1))] = src[c][i];
    int heard = -1;
    for (int i = 0; i < n; ++i) { const float a = std::abs (clean[i]); level += (a - level) * (a > level ? 0.05f : 0.0005f); if (heard < 0 && level > 0.03f) heard = i; }

    for (auto& l : loops)
    {
        if (l.layering && l.layerLag < 0) { l.layerPrint = s.print; l.layerLag = juce::roundToInt (s.timing * sr) + (s.print ? s.printLatency : 0); }
        int from = 0;
        if (l.state == loopWaiting)
        {
            int at = -1;
            if (s.startChoice == startVoice) at = heard;
            else if (s.startChoice == startNow || (! playing && ! sounding())) at = 0;
            else { const double wait = (std::ceil (run / bar - 1.0e-6) * bar - run) / bps; if (wait < n) at = juce::jmax (0, (int) wait); }
            if (at < 0) continue;
            begin (l, at, s); from = at;
        }
        if (l.state == loopRecording || l.tail > 0)
        {
            const float* in = src[l.print ? 1 : 0];
            for (int i = from; i < n; ++i)
            {
                const int index = l.recT - l.lag;
                if (l.state == loopRecording && (double) (l.recT + juce::jmax (0, -l.lag)) >= l.target)
                {
                    // The musical end. With a timing shift, the last of the sound is still arriving.
                    l.len = l.target; l.length = juce::jmin (maxLength, juce::jmax (Loop::seam, (int) std::round (l.target))); l.tail = 1; l.state = loopReady; l.freeAt = -(double) i; l.gain = 1; l.at = -1; l.seenWay = -1;
                }
                if (l.tail > 0 && index >= l.length) { finish (l); break; }
                write (l, index, in[i]); ++l.recT;
            }
        }
    }
}

void Looper::play (int k, float* out, int n, bool on, int way, int ahead)
{
    auto& l = loops[k]; std::fill_n (out, n, 0.0f);
    if (l.state != loopReady || l.length < 8) return;
    const double speed = way == wayHalf ? 0.5 : way == wayDouble ? 2.0 : 1.0, sign = way == wayReverse ? -1.0 : 1.0; double p, inc;
    if (l.beats > 0) { inc = sign * speed * bps / l.beats * l.len; p = (run + ahead * bps - l.anchor) / l.beats * l.len * speed * sign; }
    else { inc = sign * speed; p = (l.freeAt + ahead) * speed * sign; }
    p = wrap (p, l.len);
    if (l.at < 0) { l.at = p; l.fade = 0; }
    else
    {
        double jump = p - l.at; if (jump > l.len / 2) jump -= l.len; if (jump < -l.len / 2) jump += l.len;
        if (way != l.seenWay && l.seenWay >= 0) jump = 100;
        if (std::abs (jump) > 2.5) { l.oldAt = l.at; l.fade = Loop::seam; l.at = p; }     // cross over to the new place without a click
        else l.at = wrap (l.at + jump * 0.1, l.len);
    }
    l.seenWay = way;
    const double start = l.at; const float step = 1 / (0.006f * (float) sr), goal = on ? 1.0f : 0.0f;
    for (int i = 0; i < n; ++i)
    {
        float x = l.read (l.at);
        if (l.fade > 0) { const float w = (float) l.fade / Loop::seam; x += (l.read (l.oldAt) - x) * w; l.oldAt = wrap (l.oldAt + inc, l.len); --l.fade; }
        l.gain += juce::jlimit (-step, step, goal - l.gain); out[i] = x * l.gain; l.at = wrap (l.at + inc, l.len);
    }
    l.place = (float) (wrap (start - ahead * inc, l.len) / l.len);
}

void Looper::advance (int n)
{
    // Layers are written after playing, so what you hear is always the layer before.
    for (auto& l : loops)
    {
        const int size = l.length;
        if (l.state == loopReady && size > 0 && (l.layering || l.layerGain > 0))
        {
            const double inc = l.beats > 0 ? bps / l.beats * l.len : 1.0; double p = l.beats > 0 ? (run - l.anchor) / l.beats * l.len : l.freeAt;
            const float step = 1 / (0.006f * (float) sr);
            for (int i = 0; i < n; ++i, p += inc)
            {
                l.layerGain = juce::jlimit (0.0f, 1.0f, l.layerGain + (l.layering ? step : -step));
                const int at = juce::jmin (size - 1, (int) wrap (p - l.layerLag, l.len));
                if (l.layerLast < 0) { l.layerFrom = at; l.layerLast = at == 0 ? size - 1 : at - 1; }
                int gap = at - l.layerLast; if (gap < 0) gap += size; if (gap > 8) { l.layerLast = at == 0 ? size - 1 : at - 1; gap = 1; }
                const float x = history[l.layerPrint ? 1 : 0][(size_t) ((now + i) & (historySize - 1))] * l.layerGain;
                for (; gap > 0; --gap)
                {
                    l.layerLast = l.layerLast + 1 >= size ? 0 : l.layerLast + 1; auto& d = l.data[(size_t) l.layerLast];
                    if (l.layerCount < size) { l.undo[(size_t) l.layerLast] = d; ++l.layerCount; }
                    d += x;
                }
            }
            if (! l.layering && l.layerGain <= 0) { l.canUndo = true; ++l.version; }
        }
        l.freeAt += n; if (l.len > 0 && l.freeAt > l.len * 1000) l.freeAt = wrap (l.freeAt, l.len * 2);
    }
    now += n; run += n * bps;
}
}
