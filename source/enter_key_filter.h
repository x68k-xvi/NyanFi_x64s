#ifndef ENTER_KEY_FILTER_H
#define ENTER_KEY_FILTER_H

#include <cstdint>

class EnterKeyFilter {
    std::uint64_t SuppressUntil = 0;
public:
    constexpr void ObserveDialogEnter(std::uint64_t now) {
        SuppressUntil = now + 100;
    }
    // ファイルリストでの入力では抑止期間を延長しない。
    constexpr bool SuppressListEnter(std::uint64_t now) const {
        return now < SuppressUntil;
    }
};

#endif
