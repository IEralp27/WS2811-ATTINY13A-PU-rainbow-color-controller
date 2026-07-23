#include <EEPROM.h>
#include <util/delay.h>

// ---------------- AYARLAR ----------------
#define LED_PIN     1      
#define OPTO_PIN    4      
#define IND_PIN     0      
#define NUM_LEDS    30     

uint8_t aktifMod = 0;
const uint8_t MOD_SAYISI = 8; // 3 Animasyon + 5 Sabit (Kapalı dahil)
bool kesintiKaydedildi = false;
uint8_t animStep = 0;

// Renkli Nefes Sayacı
uint8_t nefesHue = 0;
uint8_t nefesHueSayac = 0;

// Hızlı Reset Sayacı (millis() KULLANMADAN)
uint8_t hizliSayac = 0;
uint8_t acikKalmaSayaci = 0; 

// ---------------- CLAUDE'UN SAF ASSEMBLY SÜRÜCÜSÜ ----------------
static inline void sendByte(uint8_t byte) {
    asm volatile(
        "sbi  %[port], %[bit]  \n\t" "sbrs %[val], 7        \n\t" "cbi  %[port], %[bit]  \n\t" "nop \n\t nop \n\t" "cbi  %[port], %[bit]  \n\t" "nop \n\t nop \n\t nop \n\t nop \n\t"
        "sbi  %[port], %[bit]  \n\t" "sbrs %[val], 6        \n\t" "cbi  %[port], %[bit]  \n\t" "nop \n\t nop \n\t" "cbi  %[port], %[bit]  \n\t" "nop \n\t nop \n\t nop \n\t nop \n\t"
        "sbi  %[port], %[bit]  \n\t" "sbrs %[val], 5        \n\t" "cbi  %[port], %[bit]  \n\t" "nop \n\t nop \n\t" "cbi  %[port], %[bit]  \n\t" "nop \n\t nop \n\t nop \n\t nop \n\t"
        "sbi  %[port], %[bit]  \n\t" "sbrs %[val], 4        \n\t" "cbi  %[port], %[bit]  \n\t" "nop \n\t nop \n\t" "cbi  %[port], %[bit]  \n\t" "nop \n\t nop \n\t nop \n\t nop \n\t"
        "sbi  %[port], %[bit]  \n\t" "sbrs %[val], 3        \n\t" "cbi  %[port], %[bit]  \n\t" "nop \n\t nop \n\t" "cbi  %[port], %[bit]  \n\t" "nop \n\t nop \n\t nop \n\t nop \n\t"
        "sbi  %[port], %[bit]  \n\t" "sbrs %[val], 2        \n\t" "cbi  %[port], %[bit]  \n\t" "nop \n\t nop \n\t" "cbi  %[port], %[bit]  \n\t" "nop \n\t nop \n\t nop \n\t nop \n\t"
        "sbi  %[port], %[bit]  \n\t" "sbrs %[val], 1        \n\t" "cbi  %[port], %[bit]  \n\t" "nop \n\t nop \n\t" "cbi  %[port], %[bit]  \n\t" "nop \n\t nop \n\t nop \n\t nop \n\t"
        "sbi  %[port], %[bit]  \n\t" "sbrs %[val], 0        \n\t" "cbi  %[port], %[bit]  \n\t" "nop \n\t nop \n\t" "cbi  %[port], %[bit]  \n\t" "nop \n\t nop \n\t nop \n\t nop \n\t"
        :
        : [port] "I" (_SFR_IO_ADDR(PORTB)), [bit] "I" (LED_PIN), [val] "r" (byte)
    );
}

void showRGB(uint8_t r, uint8_t g, uint8_t b) {
    sendByte(r); sendByte(g); sendByte(b);
}

void wheel(uint8_t pos, uint8_t &r, uint8_t &g, uint8_t &b) {
    if(pos < 85) { r = 255 - pos * 3; g = 0; b = pos * 3; }
    else if(pos < 170) { pos -= 85; r = 0; g = pos * 3; b = 255 - pos * 3; }
    else { pos -= 170; r = pos * 3; g = 255 - pos * 3; b = 0; }
}

void setup() {
    DDRB |= (1 << LED_PIN);
    DDRB |= (1 << IND_PIN);
    DDRB &= ~(1 << OPTO_PIN);
    PORTB |= (1 << OPTO_PIN);

    aktifMod = EEPROM.read(0);
    if (aktifMod >= MOD_SAYISI) aktifMod = 0;
}

void loop() {
    // ---------------- AKILLI ELEKTRİK & RESET YÖNETİMİ ----------------
    bool elektrikVar = !(PINB & (1 << OPTO_PIN));

    if (!elektrikVar && !kesintiKaydedildi) {
        acikKalmaSayaci = 0; // Kapanınca sayacı sıfırla
        hizliSayac++;        // Kapanma sayısını 1 artır

        if (hizliSayac >= 3) {
            aktifMod = 0;    // 3 Kere hızlı kapandıysa RESETLE (Mod 0'a dön)
            hizliSayac = 0;
        } else {
            aktifMod++;      // Normal kapanışta bir sonraki moda geç
            if (aktifMod >= MOD_SAYISI) aktifMod = 0;
        }

        EEPROM.write(0, aktifMod);
        kesintiKaydedildi = true;

        PORTB |= (1 << IND_PIN);
        _delay_ms(100);
        PORTB &= ~(1 << IND_PIN);

        while (PINB & (1 << OPTO_PIN)) {
            // Elektrik gelene kadar çipi uykuda beklet
        }
    }

    if (elektrikVar) {
        kesintiKaydedildi = false;
        
        // Eğer cihaz 2 saniye (100 x 20ms) boyunca aralıksız açık kalırsa,
        // hızlı kapatma sayacını (Reset kredisini) sıfırla.
        if (acikKalmaSayaci < 100) {
            acikKalmaSayaci++;
        } else {
            hizliSayac = 0; 
        }
    }

    // ---------------- ANİMASYONLAR (Tam Optimizasyonlu) ----------------
    uint8_t r = 0, g = 0, b = 0;

    cli();

    for (int i = 0; i < NUM_LEDS; i++) {
        r = 0; g = 0; b = 0; // Her LED öncesi renkleri temizle

        if (aktifMod == 0) {
            // 1. ANİMASYON: RGB KAYAN GÖKKUŞAĞI
            wheel((animStep + (i << 3)) & 255, r, g, b); 
        }
        else if (aktifMod == 1) {
            // 2. ANİMASYON: CHROME AKIŞI
            wheel((uint8_t)(animStep + i * 6), r, g, b);
        }
        else if (aktifMod == 2) {
            // 3. ANİMASYON: YANIP SÖNEREK RENK DEĞİŞTİRME (Renkli Nefes)
            uint8_t parlaklik = (animStep < 128) ? (animStep << 1) : ((255 - animStep) << 1);
            uint8_t rr, gg, bb;
            wheel(nefesHue, rr, gg, bb);
            r = ((uint16_t)rr * parlaklik) >> 8;
            g = ((uint16_t)gg * parlaklik) >> 8;
            b = ((uint16_t)bb * parlaklik) >> 8;
        }
        else if (aktifMod == 3) { r = 255; } // KIRMIZI
        else if (aktifMod == 4) { g = 255; } // YEŞİL
        else if (aktifMod == 5) { b = 255; } // MAVİ
        else if (aktifMod == 6) { r = 255; g = 255; b = 255; } // BEYAZ
        // Mod 7 (Nothing/Kapalı) - İçine bir şey yazmaya gerek yok, karanlık kalır.

        showRGB(r, g, b);
    }

    sei();

    _delay_ms(20);
    animStep++;

    // Nefes modunun rengini her 8 karede bir yavaşça değiştir
    nefesHueSayac++;
    if (nefesHueSayac >= 8) {
        nefesHueSayac = 0;
        nefesHue++;
    }
}

