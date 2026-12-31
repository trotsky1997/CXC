// SPDX-License-Identifier: Apache-2.0
#include "driver/native_link_transaction.h"
#include <cx/native_platform_linux.hpp>

int main() {
    using cx::native::retain_output_backup;
    constexpr char target[] = "./image";
    constexpr char stage[] = "./.cxc-output-123456/payload";
    constexpr char bad[] = "./.cxc-output-123456/pay\0oad";
    constexpr char link[] = "./link";
    constexpr char other[] = "pair/image";
    constexpr char bad_leaf[] = "./.cxc-output-123456/badname";
    if (!retain_output_backup(target, sizeof(target)-1, stage, sizeof(stage))) return 1;
    if (!retain_output_backup(target, sizeof(target), stage, sizeof(stage)-1)) return 2;
    if (!retain_output_backup(target, sizeof(target), bad, sizeof(bad))) return 3;
    if (!retain_output_backup(other, sizeof(other), stage, sizeof(stage))) return 4;
    if (!retain_output_backup(target, sizeof(target), bad_leaf, sizeof(bad_leaf))) return 5;
    if (!retain_output_backup(link, sizeof(link), stage, sizeof(stage))) return 6;
    if (retain_output_backup(target, sizeof(target), stage, sizeof(stage))) return 7;
    if (!retain_output_backup(target, sizeof(target), stage, sizeof(stage))) return 8;
    std::string error;
    {
        driver::NativeLinkTransactionFile tx;
        if (!tx.prepare("replaced", error)) return 9;
        if (cx::native::remove_capture_file("replaced", sizeof("replaced"))) return 10;
        auto* f = std::fopen("replaced","wb");
        if (!f || std::fwrite("other",1,5,f)!=5 || std::fclose(f)) return 11;
        f = std::fopen(tx.stage().c_str(),"wb");
        if (!f || std::fwrite("owned",1,5,f)!=5 || std::fclose(f)) return 12;
        if (tx.publish(error)) return 13;
    }
    // A rollback that no longer owns the destination must retain the
    // previous inode for recovery, even when the new name disappears.
    {
        driver::NativeLinkTransactionFile tx;
        if (!tx.prepare("recover", error)) return 14;
        auto* f = std::fopen(tx.stage().c_str(),"wb");
        if (!f || std::fclose(f) || !tx.publish(error)) return 15;
        if (cx::native::remove_capture_file("recover", sizeof("recover"))) return 16;
    }
    return 42;
}
