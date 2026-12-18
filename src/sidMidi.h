#pragma once

#include <alsa/asoundlib.h>
#include <soundtouch/SoundTouch.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <locale>
#include <sstream>
#include <vector>

class SidClock
{
    double previous = -1, period = 0;
    bool armed = false;
    std::chrono::steady_clock::time_point last;

public:
    bool running = false;
    double bpm() const { return period > 0 ? 2.5 / period : 0; }
    void reset() { *this = SidClock(); }
    void start() { armed = true; }
    void marker(const unsigned char* data, unsigned size)
    {
        if (size == 7 && data && data[0] == 0xf0 && data[1] == 0x7d &&
            data[2] == 'M' && data[3] == '1' && data[4] == 1 &&
            data[5] > 0 && data[5] <= 127 && data[6] == 0xf7)
            armed = true;
    }
    void pulse(double seconds)
    {
        const double delta = seconds - previous;
        if (previous >= 0 && delta >= 0.00625 && delta <= 0.125)
        {
            if (period == 0) period = delta;
            else period += (delta - period) * 0.08;
        }
        previous = seconds;
        last = std::chrono::steady_clock::now();
        if (armed) running = true;
        armed = false;
    }
    void expire()
    {
        if (previous >= 0 && std::chrono::steady_clock::now() - last >
                std::chrono::duration<double>(std::max(0.35, period * 6)))
            reset();
    }
};

class SidMidi
{
    snd_seq_t* seq = nullptr;
    soundtouch::SoundTouch stretch;
    std::vector<soundtouch::SAMPLETYPE> samples;
    unsigned channels = 0;

public:
    SidClock clock;
    bool follow = false;
    double native = 125;

    ~SidMidi() { if (seq) snd_seq_close(seq); }
    int clientId() const { return seq ? snd_seq_client_id(seq) : -1; }
    bool setBpm(const char* value)
    {
        // CLI and socket messages always use a decimal point, even on de_DE.
        std::istringstream input(value);
        input.imbue(std::locale::classic());
        double n;
        if (!(input >> n) || !input.eof() || !(n >= 20 && n <= 400)) return false;
        native = n;
        return true;
    }
    bool open(unsigned rate, unsigned count, const char* source = std::getenv("SID_MIDI_SOURCE"))
    {
        stretch.clear();
        stretch.setSampleRate(rate);
        stretch.setChannels(count);
        channels = count;
        clock.reset();
        if (seq) return true;
        if (snd_seq_open(&seq, "default", SND_SEQ_OPEN_DUPLEX, SND_SEQ_NONBLOCK) < 0)
            return false;
        snd_seq_set_client_name(seq, "SIDPlayFP");
        const int queue = snd_seq_alloc_queue(seq);
        if (queue < 0) return false;
        snd_seq_port_info_t* port;
        snd_seq_port_info_alloca(&port);
        snd_seq_port_info_set_name(port, "Clock In");
        snd_seq_port_info_set_capability(port, SND_SEQ_PORT_CAP_WRITE | SND_SEQ_PORT_CAP_SUBS_WRITE);
        snd_seq_port_info_set_type(port, SND_SEQ_PORT_TYPE_APPLICATION | SND_SEQ_PORT_TYPE_MIDI_GENERIC);
        snd_seq_port_info_set_timestamping(port, 1);
        snd_seq_port_info_set_timestamp_real(port, 1);
        snd_seq_port_info_set_timestamp_queue(port, queue);
        if (snd_seq_create_port(seq, port) < 0 || snd_seq_start_queue(seq, queue, nullptr) < 0 ||
                snd_seq_drain_output(seq) < 0) return false;
        // Each new player gets a fresh ALSA client. Resolve the source by
        // name instead of assuming a fixed client number across sessions.
        if (!source) source = "Midi Through:0";
        if (*source && std::strcmp(source, "none") != 0) {
            snd_seq_addr_t sender{};
            if (snd_seq_parse_address(seq, &sender, source) < 0 ||
                    snd_seq_connect_from(seq, snd_seq_port_info_get_port(port),
                                         sender.client, sender.port) < 0)
                std::fprintf(stderr, "Cannot connect MIDI source %s; Clock In remains available.\n", source);
        }
        return true;
    }
    void mode(bool enabled)
    {
        if (follow == enabled) return;
        follow = enabled;
        stretch.clear();
        clock.reset();
    }
    void poll()
    {
        if (!seq) return;
        const bool playing = clock.running;
        clock.expire();
        snd_seq_event_t* ev = nullptr;
        for (int i = 0; i < 256 && snd_seq_event_input(seq, &ev) >= 0; ++i)
        {
            if (!follow) continue;
            switch (ev->type)
            {
            case SND_SEQ_EVENT_START:
            case SND_SEQ_EVENT_CONTINUE: clock.start(); break;
            case SND_SEQ_EVENT_STOP: clock.reset(); break;
            case SND_SEQ_EVENT_SYSEX:
                clock.marker(static_cast<const unsigned char*>(ev->data.ext.ptr), ev->data.ext.len);
                break;
            case SND_SEQ_EVENT_CLOCK:
                clock.pulse(ev->time.time.tv_sec + ev->time.time.tv_nsec * 1e-9);
                break;
            }
        }
        if (playing && !clock.running) stretch.clear();
    }
    template<class Write>
    bool write(short* buffer, unsigned frames, Write output)
    {
        if (!follow || !frames || !buffer) return output(frames);
        const double ratio = clock.bpm() > 0 ? clock.bpm() / native : 1;
        stretch.setTempo(std::max(0.25, std::min(4.0, ratio)));
        samples.resize(frames * channels);
        const double scale = sizeof(soundtouch::SAMPLETYPE) == sizeof(short) ? 1 : 32768;
        for (unsigned i = 0; i < samples.size(); ++i) samples[i] = buffer[i] / scale;
        stretch.putSamples(samples.data(), frames);
        while (const unsigned n = stretch.receiveSamples(samples.data(), frames))
        {
            for (unsigned i = 0; i < n * channels; ++i)
                buffer[i] = static_cast<short>(std::max(-32768., std::min(32767., samples[i] * scale)));
            if (!output(n)) return false;
        }
        return true;
    }
};
