/* SPDX-License-Identifier: GPL-3.0-only */
#include <Arduino.h>
#include <sdkconfig.h>
#include <atomic>
#include <esp_heap_caps.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "../BoardConfig.h"
#include "../ProductIdentity.h"
#include "rtal_host.h"
#include "rtal_midi_io.h"
#if RTAL_USB_MIDI
#include "USB.h"
#include "USBMIDI.h"
#if !CONFIG_TINYUSB_MIDI_ENABLED || ARDUINO_USB_MODE
#error Enable USB-OTG (TinyUSB), or set RTAL_USB_MIDI=0 for DIN-only.
#endif
static USBMIDI usbMidi("RTAL JOVILABIUM");
#endif
static jovi_midi_parser parser;
static std::atomic<uint32_t> lastInput{0},dinBytes{0},usbPackets{0},dinTx{0},usbTx{0},dinTxDrop{0},usbTxDrop{0};
static std::atomic<uint32_t> separate{0},pollMax{0},stackFree{0};
static uint32_t lastPoll;
void rtal_midi_io_begin(){
    Serial1.setRxBufferSize(512);Serial1.begin(31250,SERIAL_8N1,RTAL_MIDI_RX,RTAL_MIDI_TX);
#if RTAL_USB_MIDI
    usbMidi.begin();USB.begin();
#endif
}
static void pollIO(){
    uint32_t now=micros();if(lastPoll){uint32_t dt=now-lastPoll;if(dt>pollMax.load())pollMax.store(dt);}lastPoll=now;
    jovi_midi_msg msg;
    for(unsigned n=0;n<64&&Serial1.available();n++){
        int b=Serial1.read();if(b<0)break;dinBytes++;
        // Approximate arrival time of queued DIN byte at 320 us/byte.
        uint32_t stamp=micros()-(uint32_t)Serial1.available()*320u;
        if(jovi_midi_byte(&parser,(uint8_t)b,stamp,&msg)){lastInput=millis();rtal_host_midi_rx(msg);}
    }
#if RTAL_USB_MIDI
    midiEventPacket_t p;
    for(unsigned n=0;n<32&&usbMidi.readPacket(&p);n++){
        usbPackets++;if((p.header>>4)==0&&jovi_midi_packet(p.header&15,p.byte1,p.byte2,p.byte3,micros(),&msg)){lastInput=millis();rtal_host_midi_rx(msg);}
    }
#endif
    uint8_t st;for(unsigned n=0;n<16&&rtal_host_midi_tx(&st);n++){
        if(Serial1.availableForWrite()>0){Serial1.write(st);dinTx++;}else dinTxDrop++;
#if RTAL_USB_MIDI
        midiEventPacket_t p={0x0f,st,0,0};if(usbMidi.writePacket(&p))usbTx++;else usbTxDrop++;
#endif
    }
}
static void midiIoTask(void*){uint32_t checked=0;for(;;){pollIO();uint32_t now=millis();if(!checked||now-checked>=1000){stackFree.store(uxTaskGetStackHighWaterMark(nullptr));checked=now;}vTaskDelay(1);}}
void rtal_midi_io_start(){
#if RTAL_MIDI_IO_TASK
    const unsigned caps=MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT;
    // Avoid sacrificing already qualified audio/GUI memory for this optional task.
    if(heap_caps_get_free_size(caps)>=48000&&heap_caps_get_largest_free_block(caps)>=6144&&xTaskCreatePinnedToCore(midiIoTask,"jovi_midi",4096,nullptr,5,nullptr,0)==pdPASS)separate.store(1);
#endif
}
void rtal_midi_io_poll(){if(!separate.load())pollIO();}
uint32_t rtal_midi_io_last_input(){return lastInput.load();}
void rtal_midi_io_stats(){Serial.printf("MIDI IO DIN=1 USB=%u DIN_BYTES=%lu USB_PACKETS=%lu DIN_TX=%lu USB_TX=%lu DIN_TX_DROP=%lu USB_TX_DROP=%lu SEPARATE=%u POLL_MAX_US=%lu STACK_FREE=%lu\n",(unsigned)RTAL_USB_MIDI,(unsigned long)dinBytes.load(),(unsigned long)usbPackets.load(),(unsigned long)dinTx.load(),(unsigned long)usbTx.load(),(unsigned long)dinTxDrop.load(),(unsigned long)usbTxDrop.load(),(unsigned)separate.load(),(unsigned long)pollMax.load(),(unsigned long)stackFree.load());}
