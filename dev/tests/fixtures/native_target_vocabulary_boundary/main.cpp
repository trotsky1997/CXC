// SPDX-License-Identifier: Apache-2.0
#include "types/fundamental_type.h"
// Public fundamental type API need not import the full target-model
// record/function catalog. The actual implementation is a separate TU.
int main() {
    using target_model::Target;
    if(static_cast<unsigned>(Target::Linux)!=0u||static_cast<unsigned>(Target::Wasm64)!=8u)return 1;
    if(FundamentalTypeSize(FundamentalType::LongInt,Target::Linux)!=8u||
       FundamentalTypeSize(FundamentalType::LongInt,Target::Wasm32)!=4u)return 2;
    if(FundamentalTypeSize(FundamentalType::NullptrT,Target::Wasm32)!=4u||
       FundamentalTypeSize(FundamentalType::NullptrT,Target::Wasm64)!=8u)return 3;
    if(FundamentalTypeSize(FundamentalType::LongDouble,Target::I386Linux)!=12u||
       FundamentalTypeSize(FundamentalType::LongDouble,Target::Linux)!=16u||
       FundamentalTypeSize(FundamentalType::LongDouble,Target::AArch64MacOS)!=8u)return 4;
    if(FloatingRepresentation(FundamentalType::LongDouble,Target::Linux)!=FundamentalType::LongDouble||
       FloatingRepresentation(FundamentalType::LongDouble,Target::AArch64Linux)!=FundamentalType::Float128||
       FloatingRepresentation(FundamentalType::LongDouble,Target::AArch64MacOS)!=FundamentalType::Double)return 5;
    return 42;
}
