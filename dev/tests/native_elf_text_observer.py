# SPDX-License-Identifier: Apache-2.0
"""Read actual sectionless Linux x64 executable text from validated RX PT_LOAD."""
import struct
def executable_text(exe,proof,d,label):
    data=exe.read_bytes()
    assert data[:6]==b"\x7fELF\x02\x01" and struct.unpack_from("<H",data,18)[0]==62
    entry,phoff=struct.unpack_from("<QQ",data,24)
    stride,count=struct.unpack_from("<HH",data,54)
    assert stride==56 and 0<count<=16 and phoff+stride*count<=len(data)
    assert entry==proof["entryAddress"] and len(data)==proof["executableBytes"]
    headers=[struct.unpack_from("<IIQQQQQQ",data,phoff+stride*i) for i in range(count)]
    rx=[p for p in headers if p[0]==1 and p[1]&1]
    assert len(rx)==1
    _,flags,offset,vaddr,_,filebytes,membytes,_=rx[0]
    assert flags==5 and filebytes==membytes and offset+filebytes<=len(data)
    # Actual native writer puts headers/padding first, text last in RX
    # extent, with rodata in its separate PT_LOAD. Link facts expose exact
    # text length. Do not disassemble ELF headers as machine instructions.
    length=proof["textBytes"];end=offset+filebytes;start=end-length
    assert length>0 and start>=phoff+count*stride and start>=offset
    address=vaddr+start-offset
    assert address<=entry<address+length
    path=d/(label+".rx-text.bin");path.write_bytes(data[start:end])
    return path,address,{"rxFileOffset":offset,"rxFileBytes":filebytes,"textFileOffset":start,"textAddress":address,"textBytes":length,"entryAddress":entry}
