/*
 * vigenere.c - Vigenère şifreleme ve çözme.
 */
#include "vigenere.h"

#include <string.h>

/* Şifreleme mi çözme mi yapılacağını belirtir. */
typedef enum {
    DIRECTION_ENCRYPT,
    DIRECTION_DECRYPT
} Direction;

const char *vig_status_message(VigStatus status)
{
    switch (status) {
    case VIG_OK:                return "başarılı";
    case VIG_ERR_NULL_ARGUMENT: return "geçersiz (NULL) argüman";
    case VIG_ERR_EMPTY_KEY:     return "anahtar boş olamaz";
    case VIG_ERR_INVALID_KEY:   return "anahtar yalnızca A-Z harflerinden oluşmalı";
    }
    return "bilinmeyen hata";
}

/*
 * Not: isalpha()/toupper() kullanmıyoruz; çünkü bunlar "locale"
 * ayarına göre Türkçe harfleri de harf sayabilir. Biz yalnızca
 * ASCII A-Z ile çalışmak istiyoruz, bu yüzden aralığı elle kontrol ediyoruz.
 */
static int is_upper_ascii(char c) { return c >= 'A' && c <= 'Z'; }
static int is_lower_ascii(char c) { return c >= 'a' && c <= 'z'; }

int vig_letter_index(char c)
{
    if (is_upper_ascii(c)) {
        return c - 'A';
    }
    if (is_lower_ascii(c)) {
        return c - 'a';
    }
    return -1;
}

VigStatus vig_validate_key(const char *key, size_t *bad_pos)
{
    size_t i;

    if (key == NULL) {
        return VIG_ERR_NULL_ARGUMENT;
    }
    if (key[0] == '\0') {
        return VIG_ERR_EMPTY_KEY;
    }
    for (i = 0; key[i] != '\0'; i++) {
        if (vig_letter_index(key[i]) < 0) {
            if (bad_pos != NULL) {
                *bad_pos = i;
            }
            return VIG_ERR_INVALID_KEY;
        }
    }
    return VIG_OK;
}

/*
 * Bir harfi alfabede 'shift' kadar ileri kaydırır (0 <= shift < 26).
 * Büyük harf büyük, küçük harf küçük kalır. Sona gelince başa sarar:
 * modüler aritmetik, yani (konum + kaydırma) mod 26.
 */
static char shift_letter(char c, int shift)
{
    char base = is_upper_ascii(c) ? 'A' : 'a';
    int offset = (c - base + shift) % VIG_ALPHABET_SIZE;
    return (char)(base + offset);
}

/*
 * Anahtar harfinden kaydırma miktarını hesaplar.
 * Şifrelemede ileri (k), çözmede geri gideriz. Geri gitmek,
 * (26 - k) kadar ileri gitmekle aynıdır; böylece negatif sayıyla uğraşmayız.
 */
static int shift_for_key_char(char key_char, Direction direction)
{
    int k = vig_letter_index(key_char);
    if (direction == DIRECTION_ENCRYPT) {
        return k;
    }
    return (VIG_ALPHABET_SIZE - k) % VIG_ALPHABET_SIZE;
}

static VigStatus transform(char *text, size_t len, const char *key,
                           Direction direction)
{
    size_t i;
    size_t key_len;
    size_t key_pos = 0; /* anahtarda sıradaki harfin konumu */
    VigStatus status = vig_validate_key(key, NULL);

    if (status != VIG_OK) {
        return status;
    }
    if (text == NULL && len > 0) {
        return VIG_ERR_NULL_ARGUMENT;
    }

    key_len = strlen(key);
    for (i = 0; i < len; i++) {
        if (vig_letter_index(text[i]) < 0) {
            continue; /* harf değil: olduğu gibi kalır, anahtar ilerlemez */
        }
        text[i] = shift_letter(text[i],
                               shift_for_key_char(key[key_pos], direction));
        key_pos = (key_pos + 1) % key_len;
    }
    return VIG_OK;
}

VigStatus vig_encrypt(char *text, size_t len, const char *key)
{
    return transform(text, len, key, DIRECTION_ENCRYPT);
}

VigStatus vig_decrypt(char *text, size_t len, const char *key)
{
    return transform(text, len, key, DIRECTION_DECRYPT);
}
