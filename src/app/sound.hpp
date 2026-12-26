// Plays one phrase of water at a time through PipeWire. Nothing is connected until the first phrase.
#pragma once
#include <memory>
#include "../pour.hpp"
namespace ullage {
class Sound {
public:
    Sound(); ~Sound();
    void play(const Phrase &p);
    void hush();
    void loudness(double v);     // 0 to 1
    bool busy();                 // true while a phrase is being heard, or would be if there were a sound device
    double at();                 // seconds into the phrase
    bool failed() const;
private:
    struct Impl; std::unique_ptr<Impl> impl_;
};
}
