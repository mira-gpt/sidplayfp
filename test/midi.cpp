#include "sidMidi.h"
#include <clocale>
#include <cassert>
#include <thread>
#include <iostream>

int main()
{
    SidMidi midi;
    std::setlocale(LC_NUMERIC, "");
    assert(midi.setBpm("125.00") && midi.native == 125);
    assert(midi.setBpm("116.55") && midi.native == 116.55);
    assert(!midi.setBpm("125.00x"));
    assert(!midi.follow);
    assert(!midi.setBpm("nan") && !midi.setBpm("401"));
    assert(midi.setBpm("100"));
    auto& clock = midi.clock;
    unsigned char marker[] = {0xf0, 0x7d, 'M', '1', 2, 16, 0xf7};
    clock.marker(marker, sizeof marker);
    clock.pulse(0);
    assert(!clock.running);
    marker[4] = 1;
    clock.marker(marker, sizeof marker);
    clock.pulse(2.5 / 128);
    assert(clock.running && std::abs(clock.bpm() - 128) < 0.001);
    assert(midi.open(44100, 1, "none"));
    midi.mode(true);
    clock.start();
    clock.pulse(0);
    clock.pulse(0.02);
    unsigned total = 0;
    short buf[512] = {};
    for (int i = 0; i < 100; ++i)
        assert(midi.write(buf, 512, [&](unsigned n) { total += n; return true; }));
    std::cout << "51200 input frames at 1.25x: " << total << " output before flush\n";
    assert(total > 34500 && total <= 42500);
    std::this_thread::sleep_for(std::chrono::milliseconds(400));
    midi.poll();
    assert(!clock.running && !clock.bpm());
    snd_seq_t* sender = nullptr;
    assert(snd_seq_open(&sender, "default", SND_SEQ_OPEN_OUTPUT, 0) >= 0);
    int port = snd_seq_create_simple_port(sender, "test", SND_SEQ_PORT_CAP_READ,
                                         SND_SEQ_PORT_TYPE_APPLICATION);
    assert(port >= 0);
    auto send = [&](unsigned char type) {
        snd_seq_event_t ev;
        snd_seq_ev_clear(&ev);
        snd_seq_ev_set_source(&ev, port);
        snd_seq_ev_set_dest(&ev, midi.clientId(), 0);
        snd_seq_ev_set_direct(&ev);
        ev.type = type;
        assert(snd_seq_event_output_direct(sender, &ev) >= 0);
    };
    send(SND_SEQ_EVENT_START);
    auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < 48; ++i) {
        std::this_thread::sleep_until(start + std::chrono::milliseconds(20*i));
        send(SND_SEQ_EVENT_CLOCK);
        midi.poll();
    }
    std::cout << "ALSA BPM: " << clock.bpm() << std::endl;
    assert(clock.running && std::abs(clock.bpm()-125) < 2);
    send(SND_SEQ_EVENT_STOP);
    midi.poll();
    assert(!clock.running);
    send(SND_SEQ_EVENT_CONTINUE);
    send(SND_SEQ_EVENT_CLOCK);
    midi.poll();
    assert(clock.running);
    snd_seq_close(sender);
    midi.mode(false);
    assert(midi.write(buf, 512, [](unsigned n) { return n == 512; }));
}
