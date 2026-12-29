/* SPDX-License-Identifier: GPL-3.0-only */
#include "../../src/rtal_sd.cpp"
#include <cassert>
#include <fstream>
struct MockDir { std::string path; MockDir(){char tmp[]="/tmp/jovi_sd_XXXXXX";assert(mkdtemp(tmp));path=tmp;SD.root=path;SD.mkdir("/RTAL_JOVILABIUM");SD.mkdir(RTAL_SD_ROOT "USER");} ~MockDir(){std::filesystem::remove_all(path);} void entry(const char *p){std::ofstream f(path+p);assert(f.good());} };
int main(int argc,char**argv){
 MockDir dir;
 if(argc>1&&!strcmp(argv[1],"empty")){rtal_sd_begin();assert(jovi_lib_online()&&!jovi_lib_count()&&scanEntries==0&&scanCandidates==0&&SD.existsCalls==2&&SD.readOpens==0);puts("SD EMPTY PASS zero slot probes, zero file opens");return 0;}
 if(argc>1&&!strcmp(argv[1],"absent")){SD.mounted=false;rtal_sd_begin();assert(!jovi_lib_online()&&!jovi_lib_count());puts("SD MOCK PASS absent-card factory-only fallback");return 0;}
 jovi_record old={0},newer={0};memcpy(old.data,"RR02",4);strcpy(old.name,"OLD");old.present=1;jovi_record_seal(&old,3,1,1);
 char path[64];pathFor(path,3,1);SD.files[path]=std::vector<uint8_t>((uint8_t*)&old,(uint8_t*)&old+sizeof old);
 newer=old;jovi_record_seal(&newer,3,2,1);pathFor(path,3,0);SD.files[path]=std::vector<uint8_t>((uint8_t*)&newer,(uint8_t*)&newer+sizeof newer);SD.files[path][48]^=1;
 for(const auto &kv:SD.files)dir.entry(kv.first.c_str());
 dir.entry(RTAL_SD_ROOT "USER/README.TXT");dir.entry(RTAL_SD_ROOT "USER/U128.A");
 if(argc>1&&!strcmp(argv[1],"ioerror")){assert(jovi_lib_init());jovi_lib_boot_record(3,&old);assert(jovi_lib_count()==1);dir.entry(RTAL_SD_ROOT "USER/U004.A");rtal_sd_begin();assert(!jovi_lib_online()&&!jovi_lib_count()&&scanErrors==1&&!jovi_lib_get(3));puts("SD IO ERROR PASS incomplete index discarded");return 0;}
 if(argc>1&&!strcmp(argv[1],"tombstone")){
    jovi_record tomb={0};jovi_record_seal(&tomb,3,2,0);pathFor(path,3,0);SD.files[path]=std::vector<uint8_t>((uint8_t*)&tomb,(uint8_t*)&tomb+sizeof tomb);
    rtal_sd_begin();assert(jovi_lib_online()&&!jovi_lib_count()&&!jovi_lib_get(3)&&reads==2&&invalid==0);puts("SD TOMBSTONE BOOT PASS deleted setup not resurrected");return 0;
 }
 if(argc>1&&!strcmp(argv[1],"full")){
    SD.files.clear();for(unsigned i=0;i<128;i++)for(unsigned j=0;j<2;j++){jovi_record r=old;jovi_record_seal(&r,i,j?1:2,1);pathFor(path,i,j);SD.files[path]=std::vector<uint8_t>((uint8_t*)&r,(uint8_t*)&r+sizeof r);dir.entry(path);}
    rtal_sd_begin();assert(jovi_lib_online()&&jovi_lib_count()==128&&scanCandidates==256&&scanEntries==258&&SD.readOpens==256&&SD.existsCalls==2&&invalid==0);for(unsigned i=0;i<128;i++)assert(jovi_lib_get(i)->generation==2);puts("SD FULL PASS 128 slots, 256 candidate opens, 2 directory probes, newest generation selected");return 0;
 }
 rtal_sd_begin();assert(scanEntries==4&&scanCandidates==2&&SD.existsCalls==2&&SD.readOpens==2);assert(jovi_lib_online()&&jovi_lib_count()==1&&jovi_lib_get(3)->generation==1&&invalid==1);
 newer=old;strcpy(newer.name,"NEW");unsigned slot,activate;
 assert(jovi_lib_submit(3,&newer,1));SD.shortWrite=true;rtal_sd_service();assert(jovi_lib_commit(&slot,&activate)==-1&&errors==1);assert(jovi_lib_get(3)->generation==1);pathFor(path,3,1);assert(SD.files[path].size()==sizeof old);
 SD.shortWrite=false;assert(jovi_lib_submit(3,&newer,1));rtal_sd_service();assert(jovi_lib_commit(&slot,&activate)==1&&writes==1&&jovi_lib_get(3)->generation==2&&!strcmp(jovi_lib_get(3)->name,"NEW"));
 jovi_record tomb={0};assert(jovi_lib_submit(3,&tomb,0));rtal_sd_service();assert(jovi_lib_commit(&slot,&activate)==1&&writes==2&&!jovi_lib_get(3));pathFor(path,3,1);assert(readRecord(path,3,tomb)&&tomb.generation==3&&!tomb.present);pathFor(path,3,0);assert(readRecord(path,3,newer)&&newer.generation==2&&newer.present);jovi_lib_boot_record(3,&newer);assert(!jovi_lib_get(3));
 printf("SD MOCK PASS boot fallback from bad CRC, short write preserves old generation, verified write, delete tombstone, stale record cannot resurrect\n");
}
