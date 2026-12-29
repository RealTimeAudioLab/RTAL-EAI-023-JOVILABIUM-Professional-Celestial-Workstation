/* SPDX-License-Identifier: GPL-3.0-only */
#include "../src/rtal_library.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stddef.h>
int main(void){
 assert(jovi_crc("123456789",9)==0xcbf43926u);assert(jovi_lib_init());
 jovi_record r={0},read;memcpy(r.name,"TEST",5);memcpy(r.data,"RR02",4);r.present=1;
 unsigned checks=0;
 for(unsigned i=0;i<128;i++){jovi_record_seal(&r,i,1,1);assert(jovi_record_valid(&r,i));assert(!jovi_record_valid(&r,(i+1)%128));jovi_lib_boot_record(i,&r);
 for(unsigned bit=0;bit<sizeof r*8;bit++){read=r;((unsigned char*)&read)[bit/8]^=1u<<(bit%8);assert(!jovi_record_valid(&read,i));checks++;}}
 assert(jovi_lib_count()==128);jovi_lib_ready(1);unsigned slot,activate;
 for(unsigned i=0;i<128;i++){r=*jovi_lib_get(i);strcpy(r.name,"NEW");assert(jovi_lib_submit(i,&r,1));assert(!jovi_lib_submit(i,&r,1));assert(jovi_lib_take(&read)&&read.generation==2&&read.slot==i);assert(!jovi_lib_take(&r));assert(!strcmp(jovi_lib_get(i)->name,"TEST"));jovi_lib_finish(0);assert(jovi_lib_commit(&slot,&activate)==-1&&slot==i&&activate);assert(!strcmp(jovi_lib_get(i)->name,"TEST"));
 assert(jovi_lib_submit(i,&r,1));assert(jovi_lib_take(&read));jovi_lib_finish(1);assert(jovi_lib_commit(&slot,&activate)==1&&slot==i);assert(!strcmp(jovi_lib_get(i)->name,"NEW"));
 jovi_record old=*jovi_lib_get(i),tomb={0};assert(jovi_lib_submit(i,&tomb,0));assert(jovi_lib_take(&read)&&read.generation==3&&!read.present);jovi_lib_finish(1);assert(jovi_lib_commit(&slot,&activate)==1);assert(!jovi_lib_get(i));jovi_lib_boot_record(i,&old);assert(!jovi_lib_get(i));char name[24];assert(!jovi_lib_name(i,name));}
 assert(!jovi_lib_count());assert(jovi_record_newer(2,0xffffffffu));assert(!jovi_record_newer(0xffffffffu,2));
 for(unsigned i=0;i<144;i++)assert(jovi_legacy_session(i)==(i<15?i:i==15?31:i+16));assert(jovi_legacy_session(144)==0);jovi_lib_boot_select(159);assert(jovi_lib_boot_id()==159);jovi_lib_select(159);assert(jovi_lib_selected()==159&&jovi_lib_selection_revision()==1);
 printf("LIB FORMAT PASS %u single-bit corruptions; 128 slots, failed-write rollback, successful commit, deletion tombstones, generation wrap and session identity\n",checks);
}
