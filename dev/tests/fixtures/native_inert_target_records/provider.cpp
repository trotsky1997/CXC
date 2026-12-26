// SPDX-License-Identifier: Apache-2.0
#include "target_model.h"
target_model::CxxAbi observed_abi(target_model::Target t){return target_model::cxx_abi(t);}
target_model::DataLayout observed_layout(target_model::Target t){return target_model::data_layout(t);}
target_model::OptimizationModel observed_costs(target_model::Target t){return target_model::optimization_model(t);}
