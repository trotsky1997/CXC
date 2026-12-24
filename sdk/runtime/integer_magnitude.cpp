// SPDX-License-Identifier: Apache-2.0
#include <cx/integer_magnitude.hpp>

namespace cx {

const char* integer_magnitude_error_message(integer_magnitude_error error) noexcept {
    switch (error) {
    case integer_magnitude_error::overflow:
        return "Integer absolute value is not representable";
    }
    return "Unknown integer magnitude error";
}

} // namespace cx
