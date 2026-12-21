#ifndef AUDIO_H
#define AUDIO_H

#include <stdint.h>
#include <psxspu.h>

#define SPU_ADDR_CHUTE  0x1010
#define SPU_ADDR_APITO  0x1810
#define SPU_ADDR_GOL    0x2010
#define SPU_ADDR_BUMBO  0x2810

static uint8_t adpcm_buf[2048];

static void criar_som_spu(uint32_t spu_addr, int blocos, int freq_div, int ruido) {
    int ptr = 0;
    uint32_t seed = 12345;
    for (int b = 0; b < blocos; b++) {
        adpcm_buf[ptr++] = (ruido) ? 0x0C : 0x02;
        adpcm_buf[ptr++] = (b == blocos - 1) ? 0x01 : 0x00;
        for (int i = 0; i < 14; i++) {
            if (ruido) {
                seed = seed * 1103515245 + 12345;
                adpcm_buf[ptr++] = (seed >> 16) & 0xFF;
            } else {
                int fase = ((b * 14 + i) / freq_div) % 2;
                adpcm_buf[ptr++] = fase ? 0x77 : 0x88;
            }
        }
    }
    SpuSetTransferMode(SPU_TRANSFER_BY_DMA);
    SpuSetTransferStartAddr(spu_addr);
    SpuWrite(adpcm_buf, blocos * 16);
    SpuIsTransferCompleted(SPU_TRANSFER_WAIT);
}

static void init_audio() {
    SpuInit();
    SpuSetCommonMasterVolume(0x3FFF, 0x3FFF);
    SpuSetCommonCDVolume(0, 0);

    criar_som_spu(SPU_ADDR_CHUTE, 32, 6, 0);
    criar_som_spu(SPU_ADDR_APITO, 64, 1, 0);
    criar_som_spu(SPU_ADDR_GOL, 120, 2, 1);
    criar_som_spu(SPU_ADDR_BUMBO, 40, 10, 0);
}

static void tocar_canal(int canal, uint32_t addr, uint16_t pitch, uint16_t vol) {
    SpuSetVoiceVolume(canal, vol, vol);
    SpuSetVoicePitch(canal, pitch);
    SpuSetVoiceStartAddr(canal, addr);
    SpuSetKey(SPU_ON, (1 << canal));
}

static void play_sfx(int id) {
    if (id == 1) {
        tocar_canal(0, SPU_ADDR_CHUTE, 0x1000, 0x3500);
    } else if (id == 2) {
        tocar_canal(1, SPU_ADDR_APITO, 0x2600, 0x3800);
    } else if (id == 3) {
        tocar_canal(2, SPU_ADDR_GOL, 0x1200, 0x3FFF);
    }
}

static void update_ambient_music(int frame_count) {
    int passo = frame_count % 90;
    if (passo == 0 || passo == 20) {
        tocar_canal(3, SPU_ADDR_BUMBO, 0x0C00, 0x1800);
    } else if (passo == 45) {
        tocar_canal(3, SPU_ADDR_BUMBO, 0x0E00, 0x2000);
    }
}

#endif
