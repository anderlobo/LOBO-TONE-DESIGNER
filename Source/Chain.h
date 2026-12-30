#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

// Order of the modules in the signal path. Saved with the session and the presets.
class Chain
{
public:
    enum Module { noise, wobble, distort, digital, space, magnetic, reverse, chorus, tremolo, echo, count };
    using Order = std::array<int, count>;

    explicit Chain (juce::AudioProcessorValueTreeState& s) : state (s) { set (defaults()); }
    static Order defaults() { return { noise, wobble, distort, digital, space, magnetic, chorus, tremolo, reverse, echo }; }
    static constexpr int slots = count - 1; // the nine boxes; Echo is always last

    Order get() const // safe on the audio thread
    {
        Order o {};
        auto p = packed.load();
        for (auto& m : o) { m = (int) (p & 15u); p >>= 4; }
        return o;
    }
    void set (Order o)
    {
        std::stable_partition (o.begin(), o.end(), [] (int m) { return m != echo; });
        uint64_t p = 0;
        for (int i = count - 1; i >= 0; --i) p = (p << 4) | (uint64_t) o[(size_t) i];
        packed = p;
        state.state.setProperty ("order", toString (o), nullptr);
    }
    void move (int from, int to)
    {
        auto o = get();
        std::vector<int> v (o.begin(), o.end());
        const int m = v[(size_t) from];
        v.erase (v.begin() + from);
        v.insert (v.begin() + to, m);
        std::copy (v.begin(), v.end(), o.begin());
        set (o);
    }
    void load (const juce::String& text) // anything invalid falls back to the default order
    {
        const auto parts = juce::StringArray::fromTokens (text, ",", "");
        Order o = defaults();
        if (parts.size() == count)
        {
            Order read {};
            int seen = 0;
            for (int i = 0; i < count; ++i)
            {
                read[(size_t) i] = juce::jlimit (0, count - 1, parts[i].getIntValue());
                seen |= 1 << read[(size_t) i];
            }
            if (seen == (1 << count) - 1) o = read;
        }
        set (o);
    }
    void sync() { load (state.state.getProperty ("order").toString()); }

private:
    static juce::String toString (const Order& o)
    {
        juce::StringArray a;
        for (int m : o) a.add (juce::String (m));
        return a.joinIntoString (",");
    }
    juce::AudioProcessorValueTreeState& state;
    std::atomic<uint64_t> packed { 0 };
};
