// SPDX-License-Identifier: Apache-2.0
// Original Chaos authors. Reused by permission from WenHuaYiYang/Chaos-Module
// at b2dcd6b9315552d5becce52a2181cc322f8f9a51, supervisor/src/blur_params.rs (validation and conversion).
pub(crate) const COUNT: usize = 21;
// Stable BVP1/BVP2 prefix; new fields match blur_v2_params.h.
pub(crate) const DEFAULTS: [u32; COUNT] = [12,70,31,75,38,500,12,100,100,100,0,0,0,0,75,100,0,0,0,0,500];
pub(crate) const MIN: [u32; COUNT] = [0,0,0,0,0,100,0,0,0,0,0,0,0,0,0,0,0,0,0,0,100];
pub(crate) const MAX: [u32; COUNT] = [40,200,200,100,100,5000,40,100,200,200,255,255,255,100,200,200,255,255,255,100,5000];
pub(crate) const fn is_button(index: usize) -> bool {
    matches!(index,2..=6 | 14..=19)
}
fn valid(v: &[u32; COUNT]) -> bool { (0..COUNT).all(|i| v[i]>=MIN[i] && v[i]<=MAX[i]) }
const CONFIG_LEN: usize = 4 + COUNT * 2 + 1;
fn encode(v: &[u32; COUNT]) -> [u8; CONFIG_LEN] {
    let mut out=[0u8; CONFIG_LEN];out[..4].copy_from_slice(b"BVP3");
    for i in 0..COUNT { out[4+i*2..6+i*2].copy_from_slice(&(v[i] as u16).to_le_bytes()); }
    out[CONFIG_LEN-1]=out[..CONFIG_LEN-1].iter().fold(0xa5,|a,b|a^b);out
}
pub fn decode(data: &[u8]) -> Option<[u32;COUNT]> {
    let fields=if data.len()==17 && &data[..4]==b"BVP1" {6}
        else if data.len()==19 && &data[..4]==b"BVP2" {7}
        else if data.len()==CONFIG_LEN && &data[..4]==b"BVP3" {COUNT}
        else {return None;};
    let last=data.len()-1;
    if data[..last].iter().fold(0xa5,|a,b|a^b)!=data[last] {return None;}
    let mut v=DEFAULTS;
    for i in 0..fields {v[i]=u16::from_le_bytes([data[4+i*2],data[5+i*2]]) as u32;}
    if !valid(&v) {return None;}
    if fields<COUNT {
        // Validate against the original formats before converting their values.
        if v[0]<1 || v[1]<10 || v[1]>100 || v[2]>100 || v[5]>2000 || (fields==7 && v[6]<1) {return None;}
        if fields==6 {v[6]=v[0];v[2]=(v[1]*v[2]+50)/100;}
        v[20]=v[5];
    }
    Some(v)
}
