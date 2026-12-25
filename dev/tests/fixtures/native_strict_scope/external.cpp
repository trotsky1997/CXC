// SPDX-License-Identifier: Apache-2.0
int external();
int unknown_call() {
    return external();
}
