#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Independent decimal reference for the exact binary-valued fixture inputs."""
from decimal import Decimal as D, localcontext, ROUND_HALF_EVEN
import sys

inputs=['0.125','0.5','1','2','10','100','1000','32768','1048576','-1048576','-3.5','1048575.75']
def atan_inverse(n):
    x=D(1)/n;s=x;t=x;k=1
    while True:
        t*=-x*x;k+=2;new=s+t/k
        if new==s:return s
        s=new
def sine(x,pi):
    q=(x/(pi/2)).to_integral_value(rounding=ROUND_HALF_EVEN)
    r=x-q*pi/2;s=r;st=r;c=D(1);ct=c
    for n in range(1,80):
        ct*=-(r*r)/D((2*n-1)*(2*n));c+=ct
        st*=-(r*r)/D((2*n)*(2*n+1));s+=st
    return [s,c,-s,-c][int(q)%4]
def binary_bits(x,p,bias):
    sign=int(x<0);x=abs(x);e=0
    while x<D(1):x*=2;e-=1
    while x>=2:x/=2;e+=1
    sig=int((x*(D(2)**(p-1))).to_integral_value(rounding=ROUND_HALF_EVEN))
    if sig==1<<p:sig>>=1;e+=1
    return (sign<<(31 if p==24 else 63))|((e+bias)<<(p-1))|(sig-(1<<(p-1)))
with localcontext() as c:
    c.prec=100
    pi=16*atan_inverse(5)-4*atan_inverse(239)
    print('// Independent 100-digit Decimal Machin pi / series; exact binary fixture inputs.')
    for inp in inputs:
        x=sine(D(inp),pi)
        val=inp if '.' in inp else inp+'.0'
        print(f'CX_SINE_CASE({val}L,{x:.45g}L,0x{binary_bits(x,24,127):08x}u,0x{binary_bits(x,53,1023):016x}ul)')
