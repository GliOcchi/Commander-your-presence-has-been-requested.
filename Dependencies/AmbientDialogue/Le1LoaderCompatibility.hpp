#pragma once

#include <SPI.h>

namespace overlap {

constexpr bool acceptsLe1SpiHost(SPIReturn status, SPIGameVersion game) noexcept {
    // LEBinkProxy 2.0.0.14 can return status 14 after writing a valid host.
    return game == SPIGameVersion::LE1 &&
        (status == SPIReturn::Success || status == SPIReturn::FailureUnsupportedYet);
}

} // namespace overlap
