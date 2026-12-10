#ifndef ENTER_KEY_FILTER_H
#define ENTER_KEY_FILTER_H

#include <cstdint>

// Treat a burst of fresh Enter down/up pairs as one operation.
class EnterKeyFilter {
    bool Seen = false;
    std::uint32_t LastTime = 0;
public:
    // Record confirmations without suppressing input inside the dialog itself.
    void Observe(std::uint32_t timestamp) {
        Seen = true;
        LastTime = timestamp;
    }
    bool Accept(std::uint32_t timestamp, bool autorepeat) {
        const bool in_burst = Seen && std::uint32_t(timestamp - LastTime)<100;
        Observe(timestamp);
        return !autorepeat && !in_burst;
    }
};

#endif
