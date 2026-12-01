/*
 * vigenere.h - Vigenère şifreleme ve çözme işlemleri.
 *
 * Vigenère şifresinde her harf, anahtardaki sıradaki harf kadar
 * alfabede ileri kaydırılır. Örnek: anahtar "B" ise A->B, B->C ... Z->A.
 * Anahtar "LEMON" ise 1. harf L (11), 2. harf E (4), ... kadar kaydırılır
 * ve anahtar bitince baştan tekrar edilir.
 */
#ifndef VIGENERE_H
#define VIGENERE_H

#include <stddef.h>

/* İngiliz alfabesindeki harf sayısı (A-Z). */
#define VIG_ALPHABET_SIZE 26

/* Şifreleme fonksiyonlarının dönüş kodları. */
typedef enum {
    VIG_OK = 0,
    VIG_ERR_NULL_ARGUMENT,   /* NULL işaretçi verildi                 */
    VIG_ERR_EMPTY_KEY,       /* anahtar boş ("")                      */
    VIG_ERR_INVALID_KEY      /* anahtarda A-Z / a-z dışında karakter  */
} VigStatus;

/* Hata kodunu okunabilir Türkçe mesaja çevirir. */
const char *vig_status_message(VigStatus status);

/*
 * Karakter ASCII bir harf ise (A-Z veya a-z) alfabedeki sırasını (0-25),
 * değilse -1 döndürür. Türkçe harfler (ç, ş, ğ...) harf sayılmaz.
 */
int vig_letter_index(char c);

/*
 * Anahtarı doğrular. Geçersizse ve bad_pos NULL değilse, ilk hatalı
 * karakterin konumu (0'dan başlayarak) bad_pos'a yazılır.
 */
VigStatus vig_validate_key(const char *key, size_t *bad_pos);

/*
 * text içindeki ilk len baytı yerinde (in-place) şifreler / çözer.
 * Harf olmayan karakterler değişmez ve anahtarı ilerletmez.
 * Büyük/küçük harf korunur; anahtar büyük/küçük harf duyarsızdır.
 */
VigStatus vig_encrypt(char *text, size_t len, const char *key);
VigStatus vig_decrypt(char *text, size_t len, const char *key);

#endif /* VIGENERE_H */
