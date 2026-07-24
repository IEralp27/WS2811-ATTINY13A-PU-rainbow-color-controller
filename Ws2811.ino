#include <EEPROM.h>
#include <util/delay.h>
#include <avr/pgmspace.h>

// ---------------- AYARLAR ----------------
#define LED_PIN     1      
#define OPTO_PIN    4      
#define IND_PIN     0      
#define NUM_LEDS    30     

uint8_t aktifMod = 0;
const uint8_t MOD_SAYISI = 9; 
bool kesintiKaydedildi = false;
uint8_t animStep = 0;

// Zaman Takibi (animasyon için)

// Elektrik kesinti SÜRESİNE göre 3 farklı davranış
const uint16_t MIN_GERCEK_KESINTI = 150;  // ms - bunun altı gürültü/kıvılcım sayılır, yok sayılır
const uint16_t RESET_ESIK_ALT     = 1750; // ms - bu ve üstü RESET tetikler
const uint16_t RESET_ESIK_UST     = 2555; // ms - bu ve üstü HİÇBİR ŞEY YAPMA (mevcut modu koru)



uint8_t nefesHue = 0;
uint8_t nefesHueSayac = 0;

const uint8_t nefesPalet[8][3] PROGMEM = {
    {255,   0,   0}, 
    {  0, 255, 128}, 
    {255, 100,   0}, 
    {255,  20, 147}, 
    {160,  32, 240}, 
    { 25,  25, 112}, 
    {  0, 128, 128}, 
    { 30, 144, 255}  
};

// ---------------- ASSEMBLY SURUCUSU ----------------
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
    bool elektrikVar = !(PINB & (1 << OPTO_PIN));

    if (!elektrikVar && !kesintiKaydedildi) {
        kesintiKaydedildi = true;

        PORTB |= (1 << IND_PIN); // Kesinti başlar başlamaz LED yanar

        // Elektrik ne kadar süre kapalı kalacak, ölçüyoruz (power geri gelene kadar bekliyoruz)
        uint16_t offSuresiMs = 0;
        while (PINB & (1 << OPTO_PIN)) {
            _delay_ms(50);
            offSuresiMs += 50;

            if (offSuresiMs >= RESET_ESIK_ALT) {
                PORTB &= ~(1 << IND_PIN); // Reset bölgesine girildi - LED söner, bir daha yanmaz
            }

            if (offSuresiMs > 10000) break; // güvenlik: 10sn'den uzunsa gerçek uzun kesinti, çık
        }

        PORTB &= ~(1 << IND_PIN); // güvenlik: her ihtimalde LED kapalı kalsın

        if (offSuresiMs < MIN_GERCEK_KESINTI) {
            // Gürültü/kıvılcım - hiçbir şey yapma
        }
        else if (offSuresiMs < RESET_ESIK_ALT) {
            // NORMAL: bir sonraki moda geç
            aktifMod++;
            if (aktifMod >= MOD_SAYISI) aktifMod = 0;
            EEPROM.write(0, aktifMod);
        }
        else if (offSuresiMs < RESET_ESIK_UST) {
            // RESET: mod 0'a dön
            aktifMod = 0;
            EEPROM.write(0, aktifMod);
        }
        else {
            // HİÇBİR ŞEY YAPMA: mevcut mod korunur (zaten EEPROM'da kayıtlı)
        }
    }

    if (elektrikVar) {
        kesintiKaydedildi = false;
    }

    // ---------------- ANIMASYONLAR ----------------
    uint8_t r = 0, g = 0, b = 0;

    cli();

    for (int i = 0; i < NUM_LEDS; i++) {
        r = 0; g = 0; b = 0;

        if (aktifMod == 0) {
            wheel((animStep + (i << 3)) & 255, r, g, b);
        }
        else if (aktifMod == 1) {
            wheel((uint8_t)(animStep + i * 6), r, g, b);
        }
        else if (aktifMod == 2) {
            uint8_t parlaklik = (animStep < 128) ? (animStep << 1) : ((255 - animStep) << 1);
            uint8_t index = (nefesHue / 32) % 8;
            uint8_t rr = pgm_read_byte(&nefesPalet[index][0]);
            uint8_t gg = pgm_read_byte(&nefesPalet[index][1]);
            uint8_t bb = pgm_read_byte(&nefesPalet[index][2]);
            r = ((uint16_t)rr * parlaklik) >> 8;
            g = ((uint16_t)gg * parlaklik) >> 8;
            b = ((uint16_t)bb * parlaklik) >> 8;
        }
        else if (aktifMod == 3) { r = 255; }
        else if (aktifMod == 4) { g = 255; }
        else if (aktifMod == 5) { b = 255; }
        else if (aktifMod == 6) { r = 255; g = 255; b = 255; }
        else if (aktifMod == 7) { r = 200; g = 0;   b = 255; }

        showRGB(r, g, b);
    }

    sei();

    _delay_ms(20);

    animStep++;

    nefesHueSayac++;
    if (nefesHueSayac >= 8) {
        nefesHueSayac = 0;
        nefesHue++;
    }
}
