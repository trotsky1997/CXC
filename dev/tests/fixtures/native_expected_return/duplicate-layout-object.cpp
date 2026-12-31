// SPDX-License-Identifier: Apache-2.0
#include "provider.cpp"
extern "C" const unsigned long s40_duplicate_layout[6]={
    sizeof(cxrt::DispatchResult),alignof(cxrt::DispatchResult),
    sizeof(std::unexpected<cxrt::DispatchError>),alignof(std::unexpected<cxrt::DispatchError>),
    sizeof(cxrt::DispatchError),alignof(cxrt::DispatchError)
};
