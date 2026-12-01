/*
 * cracker.h - Anahtarı bilmeden Vigenère şifreli metni kırma.
 *
 * Yöntem iki adımdan oluşur:
 *   1) Anahtar uzunluğunu Index of Coincidence (IoC) ile bulmak.
 *   2) Her anahtar harfini ki-kare (chi-squared) frekans testiyle bulmak.
 * Ayrıntılı açıklama cracker.c ve README.md içindedir.
 */
#ifndef CRACKER_H
#define CRACKER_H

#include <stddef.h>

/* Varsayılan olarak denenen en büyük anahtar uzunluğu. */
#define CRACK_DEFAULT_MAX_KEY_LEN 20u
/* --max-len için kabul edilen en büyük değer. */
#define CRACK_MAX_KEY_LEN_LIMIT 100u
/* Bundan az harf içeren metinlerde sonuç güvenilir değildir. */
#define CRACK_MIN_RELIABLE_LETTERS 200u

/* İngilizce metnin beklenen IoC değeri. */
#define CRACK_ENGLISH_IOC 0.066
/* Tamamen rastgele harflerin IoC değeri (yaklaşık 1/26). */
#define CRACK_RANDOM_IOC 0.038

typedef enum {
    CRACK_OK = 0,
    CRACK_ERR_NULL_ARGUMENT,
    CRACK_ERR_TOO_FEW_LETTERS, /* metinde analiz için yeterli harf yok */
    CRACK_ERR_INVALID_MAX_LEN, /* max_key_len 0 ya da sınırın üstünde  */
    CRACK_ERR_NO_MEMORY
} CrackStatus;

/* Bir anahtar uzunluğu için hesaplanan ortalama IoC. */
typedef struct {
    size_t key_len;
    double avg_ioc;
} KeyLengthScore;

typedef struct {
    char *key;               /* bulunan anahtar (büyük harf, '\0' ile biter) */
    size_t key_len;
    KeyLengthScore *scores;  /* scores[i] = (i + 1) uzunluğunun skoru         */
    size_t score_count;      /* denenen uzunluk sayısı                        */
    size_t letter_count;     /* metindeki A-Z harf sayısı                     */
} CrackResult;

const char *crack_status_message(CrackStatus status);

/*
 * text içindeki ilk len baytı analiz eder ve anahtarı tahmin eder.
 * 1'den max_key_len'e kadar uzunluklar denenir; ancak metin kısaysa
 * üst sınır, her sütuna yeterli harf düşecek şekilde küçültülür
 * (gerçekte denenen sayı result->score_count'tadır).
 * Başarılı olursa result, crack_result_free ile serbest bırakılmalıdır.
 */
CrackStatus crack_vigenere(const char *text, size_t len, size_t max_key_len,
                           CrackResult *result);

void crack_result_free(CrackResult *result);

/*
 * En yüksek IoC'ye sahip en fazla 'top' uzunluğu, IoC'ye göre büyükten
 * küçüğe sıralayıp out dizisine yazar. Yazılan eleman sayısını döndürür.
 * out en az 'top' eleman alabilmelidir.
 */
size_t crack_top_lengths(const CrackResult *result, size_t top,
                         KeyLengthScore *out);

/*
 * 26 harfin sayımlarından Index of Coincidence hesaplar.
 * total < 2 ise 0 döndürür. (Testlerde de kullanılır.)
 */
double crack_index_of_coincidence(const size_t counts[], size_t total);

#endif /* CRACKER_H */
