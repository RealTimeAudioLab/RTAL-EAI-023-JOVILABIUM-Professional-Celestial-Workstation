/* SPDX-License-Identifier: GPL-3.0-only */
#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include <cstring>
#include <dirent.h>
#include <errno.h>
#include "../BoardConfig.h"
#include "../ProductIdentity.h"
#include "rtal_library.h"
#include "rtal_sd.h"
static SPIClass cardBus(HSPI);
static void closeCard(){SD.end();cardBus.end();}
static unsigned reads,invalid,writes,errors;
static unsigned scanEntries,scanCandidates,scanErrors;
static uint32_t mountMs,dirsMs,indexMs,sdTotalMs;
// Exact Uxxx.A/B names (FAT short filenames), case-insensitive.
static bool slotName(const char *n,unsigned &slot,unsigned &parity){
    if(strlen(n)!=6||(n[0]!='U'&&n[0]!='u')||n[4]!='.')return false;
    if(n[5]=='A'||n[5]=='a')parity=0;else if(n[5]=='B'||n[5]=='b')parity=1;else return false;
    slot=0;for(unsigned i=1;i<=3;i++){if(n[i]<'0'||n[i]>'9')return false;slot=slot*10u+(unsigned)(n[i]-'0');}
    return slot<JOVI_USERS;
}
// Boot-only, sole filesystem owner. POSIX readdir distinguishes error/EOF.
// Open only actual candidate files; never probe all 256 possible paths.
static bool indexDirectory(){
    const char *mount=SD.mountpoint();char directory[96];
    if(!mount)return false;
    int n=snprintf(directory,sizeof directory,"%s" RTAL_SD_ROOT "USER",mount);
    if(n<0||(unsigned)n>=sizeof directory)return false;
    DIR *dir=opendir(directory);if(!dir)return false;
    bool ok=true;
    for(;;){
        errno=0;struct dirent *entry=readdir(dir);
        if(!entry){if(errno)ok=false;break;}
        if(!strcmp(entry->d_name,".")||!strcmp(entry->d_name,".."))continue;
        scanEntries++;unsigned slot,parity;
        if(!slotName(entry->d_name,slot,parity))continue;
        scanCandidates++;char path[64];snprintf(path,sizeof path,RTAL_SD_ROOT "USER/%.6s",entry->d_name);
        File f=SD.open(path,FILE_READ);
        if(!f){ok=false;break;}
        if(f.isDirectory()||f.size()!=sizeof(jovi_record)){invalid++;f.close();continue;}
        jovi_record r;size_t got=f.read((uint8_t*)&r,sizeof r);f.close();
        if(got!=sizeof r){ok=false;break;}
        if(jovi_record_valid(&r,slot)&&(r.generation&1u)==parity){reads++;jovi_lib_boot_record(slot,&r);}else invalid++;
        // Yield for large libraries without running audio or accepting edits yet.
        if((scanCandidates&7u)==0)delay(1);
    }
    if(closedir(dir)!=0)ok=false;
    return ok;
}
static bool readRecord(const char *path,unsigned slot,jovi_record &r){
    if(!SD.exists(path))return false;
    File f=SD.open(path,FILE_READ);if(!f)return false;
    bool ok=f.size()==sizeof r&&f.read((uint8_t*)&r,sizeof r)==sizeof r&&jovi_record_valid(&r,slot);f.close();
    if(ok)reads++;else invalid++;return ok;
}
static void pathFor(char *p,unsigned slot,unsigned parity){snprintf(p,64,RTAL_SD_ROOT "USER/U%03u.%c",slot,parity?'B':'A');}
void rtal_sd_begin(){
    uint32_t start=millis();
    if(!RTAL_SD_ENABLE){if(RTAL_SERIAL_LOGS)Serial.println("SD DISABLED; FACTORY ONLY");return;}
    if(!jovi_lib_init()){if(RTAL_SERIAL_LOGS)Serial.println("SD CACHE ALLOC FAILED; FACTORY ONLY");return;}
    uint32_t phase=millis();cardBus.begin(RTAL_SD_SCK,RTAL_SD_MISO,RTAL_SD_MOSI,RTAL_SD_CS);
    bool mounted=SD.begin(RTAL_SD_CS,cardBus,RTAL_SD_HZ)&&SD.cardType()!=CARD_NONE;mountMs=millis()-phase;
    if(!mounted){if(RTAL_SERIAL_LOGS)Serial.println("SD OFFLINE; FACTORY ONLY");closeCard();sdTotalMs=millis()-start;return;}
    phase=millis();
    bool dirs=(SD.exists("/RTAL_JOVILABIUM")||SD.mkdir("/RTAL_JOVILABIUM"))&&(SD.exists(RTAL_SD_ROOT "USER")||SD.mkdir(RTAL_SD_ROOT "USER"));dirsMs=millis()-phase;
    if(!dirs){if(RTAL_SERIAL_LOGS)Serial.println("SD DIR ERROR; FACTORY ONLY");closeCard();sdTotalMs=millis()-start;return;}
    phase=millis();bool indexed=indexDirectory();indexMs=millis()-phase;
    if(!indexed){scanErrors++;jovi_lib_boot_reset();closeCard();sdTotalMs=millis()-start;if(RTAL_SERIAL_LOGS)Serial.println("SD INDEX IO ERROR; FACTORY ONLY");return;}
    jovi_lib_ready(1);sdTotalMs=millis()-start;
    if(RTAL_SERIAL_LOGS)Serial.printf("SD READY USERS=%u VALID_FILES=%u INVALID=%u\n",jovi_lib_count(),reads,invalid);
    if(RTAL_SERIAL_LOGS)rtal_sd_boot_stats();
}
void rtal_sd_service(){
    jovi_record r,check;if(!jovi_lib_take(&r))return;
    char path[64];pathFor(path,r.slot,r.generation&1u);
    // Never touch the previous generation. Remove only the inactive file;
    // FILE_WRITE semantics vary; explicit remove ensures exact length.
    bool ok=!SD.exists(path)||SD.remove(path);
    if(ok){File f=SD.open(path,FILE_WRITE);ok=!!f;if(ok){ok=f.write((const uint8_t*)&r,sizeof r)==sizeof r;f.flush();f.close();}}
    if(ok)ok=readRecord(path,r.slot,check)&&!memcmp(&r,&check,sizeof r);
    if(ok)writes++;else {errors++;if(SD.exists(path))SD.remove(path);}
    jovi_lib_finish(ok);if(RTAL_SERIAL_LOGS)Serial.printf("SD WRITE %s U%03u GEN=%lu\n",ok?"VERIFIED":"ERROR",(unsigned)r.slot,(unsigned long)r.generation);
}
void rtal_sd_stats(){Serial.printf("SD ONLINE=%u USERS=%u READS=%u INVALID=%u WRITES=%u ERRORS=%u BUSY=%u STATUS=%u SESSION=%u\n",jovi_lib_online(),jovi_lib_count(),reads,invalid,writes,errors,jovi_lib_busy(),jovi_lib_status(),jovi_lib_selected());}

void rtal_sd_boot_stats(){Serial.printf("SD BOOT MOUNT_MS=%lu DIR_MS=%lu INDEX_MS=%lu TOTAL_MS=%lu ENTRIES=%u CANDIDATES=%u SCAN_ERRORS=%u\n",(unsigned long)mountMs,(unsigned long)dirsMs,(unsigned long)indexMs,(unsigned long)sdTotalMs,scanEntries,scanCandidates,scanErrors);}
