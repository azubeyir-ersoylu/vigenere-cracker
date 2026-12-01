/*
 * cracker.c - Anahtarı bilmeden Vigenère şifreli metni kırma.
 *
 * TEMEL FİKİR
 * Anahtar uzunluğu L ise, metindeki 1., (L+1)., (2L+1). ... harflerin
 * hepsi AYNI anahtar harfiyle kaydırılmıştır. Bu harfleri bir "sütun"da
 * toplarsak, o sütun aslında basit bir Sezar şifresidir. Sezar şifresi
 * harf frekanslarını değiştirmez, sadece kaydırır. Bu iki gözlem,
 * önce L'yi, sonra her sütunun kaydırma miktarını bulmamızı sağlar.
 */
#include "cracker.h"
#include "vigenere.h"

#include <stdlib.h>
#include <string.h>

/*
 * Anahtar uzunluğu kabul eşiği.
 * Rastgele IoC (0.038) ile İngilizce IoC (0.066) arasındaki yolun
 * %75'ine ulaşan ilk uzunluğu "doğru" kabul ederiz:
 *     eşik = 0.038 + 0.75 * (0.066 - 0.038) = 0.059
 * Yanlış uzunluklarda sütunlar birden fazla kaydırmanın karışımı
 * olduğu için IoC genellikle 0.040-0.055 aralığında kalır.
 */
#define IOC_THRESHOLD_FRACTION 0.75

/*
 * Hiçbir uzunluk eşiği geçemezse (ör. metin kısa ya da İngilizce değil)
 * en yüksek IoC'nin bu oranına ulaşan EN KÜÇÜK uzunluk seçilir.
 * Böylece katlara (2L, 3L...) yine kanmamış oluruz.
 */
#define FALLBACK_RATIO_OF_BEST 0.90

/*
 * Her sütunda en az bu kadar harf olmalı; yoksa IoC anlamsızlaşır.
 * (2 harflik bir sütunun IoC'si ya 0 ya 1'dir!)
 */
#define MIN_LETTERS_PER_COLUMN 5u

/* IoC hesaplanabilmesi için gereken en az harf sayısı. */
#define MIN_LETTERS_FOR_IOC 2u

/*
 * İngilizce harf frekansları (yüzde olarak), A'dan Z'ye.
 * Örneğin İngilizce bir metindeki harflerin yaklaşık %12.7'si 'E'dir.
 */
static const double ENGLISH_FREQ_PERCENT[VIG_ALPHABET_SIZE] = {
    8.167, 1.492, 2.782, 4.253, 12.702, 2.228, 2.015, /* A-G */
    6.094, 6.966, 0.153, 0.772, 4.025,  2.406, 6.749, /* H-N */
    7.507, 1.929, 0.095, 5.987, 6.327,  9.056, 2.758, /* O-U */
    0.978, 2.360, 0.150, 1.974, 0.074                 /* V-Z */
};
#define PERCENT 100.0

const char *crack_status_message(CrackStatus status)
{
    switch (status) {
    case CRACK_OK:                  return "başarılı";
    case CRACK_ERR_NULL_ARGUMENT:   return "geçersiz (NULL) argüman";
    case CRACK_ERR_TOO_FEW_LETTERS: return "metinde kırma için yeterli harf yok (en az 2 harf gerekli)";
    case CRACK_ERR_INVALID_MAX_LEN: return "en büyük anahtar uzunluğu geçersiz";
    case CRACK_ERR_NO_MEMORY:       return "bellek yetersiz";
    }
    return "bilinmeyen hata";
}

void crack_result_free(CrackResult *result)
{
    if (result == NULL) {
        return;
    }
    free(result->key);
    free(result->scores);
    memset(result, 0, sizeof(*result));
}

/* ------------------------------------------------------------------ */
/* Yardımcılar                                                         */
/* ------------------------------------------------------------------ */

/* Metindeki harf sayısını döndürür (harf olmayanlar atlanır). */
static size_t count_letters(const char *text, size_t len)
{
    size_t i;
    size_t count = 0;
    for (i = 0; i < len; i++) {
        if (vig_letter_index(text[i]) >= 0) {
            count++;
        }
    }
    return count;
}

/*
 * Yalnızca harfleri 0-25 sayılarına çevirip yeni bir diziye kopyalar.
 * Boşluk, noktalama vb. anahtarı ilerletmediği için analizde de yok sayılır.
 */
static unsigned char *extract_letters(const char *text, size_t len,
                                      size_t letter_count)
{
    size_t i;
    size_t n = 0;
    unsigned char *letters = malloc(letter_count);

    if (letters == NULL) {
        return NULL;
    }
    for (i = 0; i < len; i++) {
        int index = vig_letter_index(text[i]);
        if (index >= 0) {
            letters[n++] = (unsigned char)index;
        }
    }
    return letters;
}

/*
 * 'column'. sütunun harf sayımlarını çıkarır: letters[column],
 * letters[column + key_len], letters[column + 2*key_len], ...
 * Sütundaki toplam harf sayısını döndürür.
 */
static size_t count_column(const unsigned char *letters, size_t letter_count,
                           size_t key_len, size_t column,
                           size_t counts[VIG_ALPHABET_SIZE])
{
    size_t i;
    size_t total = 0;

    memset(counts, 0, VIG_ALPHABET_SIZE * sizeof(counts[0]));
    for (i = column; i < letter_count; i += key_len) {
        counts[letters[i]]++;
        total++;
    }
    return total;
}

/* ------------------------------------------------------------------ */
/* 1. ADIM: Index of Coincidence ile anahtar uzunluğu                  */
/* ------------------------------------------------------------------ */

/*
 * INDEX OF COINCIDENCE (IoC) - "Çakışma İndeksi"
 *
 * Soru: Metinden rastgele İKİ harf seçersek, ikisinin AYNI harf olma
 * olasılığı nedir?
 *
 *            Σ  n_i * (n_i - 1)
 *   IoC  =  -------------------      (i = A..Z)
 *              N * (N - 1)
 *
 *   n_i : i harfinin kaç kez geçtiği,  N : toplam harf sayısı.
 *
 * Pay: aynı harften oluşan çiftlerin sayısı; payda: tüm çiftlerin sayısı.
 *
 * - İngilizcede bazı harfler (E, T, A) çok sık geçtiği için bu olasılık
 *   yüksektir: yaklaşık 0.066.
 * - Harfler tamamen rastgele dağılsaydı olasılık 1/26 ~ 0.038 olurdu.
 *
 * Sezar kaydırması harflerin "adını" değiştirir ama sayımlarını
 * değiştirmez; bu yüzden tek bir anahtar harfiyle şifrelenmiş bir sütunun
 * IoC'si hâlâ ~0.066'dır. Yanlış L seçersek sütunda farklı kaydırmalar
 * karışır, dağılım düzleşir ve IoC rastgeleye (0.038) yaklaşır.
 */
double crack_index_of_coincidence(const size_t counts[], size_t total)
{
    size_t i;
    double same_pairs = 0.0;

    if (counts == NULL || total < MIN_LETTERS_FOR_IOC) {
        return 0.0;
    }
    for (i = 0; i < VIG_ALPHABET_SIZE; i++) {
        double n = (double)counts[i];
        same_pairs += n * (n - 1.0);
    }
    return same_pairs / ((double)total * ((double)total - 1.0));
}

/* Metni key_len sütuna böler ve sütunların ortalama IoC'sini döndürür. */
static double average_column_ioc(const unsigned char *letters,
                                 size_t letter_count, size_t key_len)
{
    size_t column;
    size_t counts[VIG_ALPHABET_SIZE];
    size_t valid_columns = 0;
    double ioc_sum = 0.0;

    for (column = 0; column < key_len; column++) {
        size_t total = count_column(letters, letter_count, key_len,
                                    column, counts);
        if (total >= MIN_LETTERS_FOR_IOC) {
            ioc_sum += crack_index_of_coincidence(counts, total);
            valid_columns++;
        }
    }
    return valid_columns > 0 ? ioc_sum / (double)valid_columns : 0.0;
}

/*
 * Kısa metinlerde büyük uzunluklar anlamsızdır: her sütuna en az
 * MIN_LETTERS_PER_COLUMN harf düşecek şekilde üst sınırı küçültürüz.
 */
static size_t effective_max_len(size_t requested, size_t letter_count)
{
    size_t limit = letter_count / MIN_LETTERS_PER_COLUMN;
    if (limit < 1) {
        limit = 1;
    }
    return requested < limit ? requested : limit;
}

/*
 * Anahtar uzunluğunu seçer.
 *
 * DİKKAT - KATLAR TUZAĞI: Gerçek uzunluk 5 ise 10, 15, 20 de yüksek IoC
 * verir; çünkü 10 sütuna bölünce her sütun yine tek bir anahtar harfiyle
 * şifrelenmiştir (sadece daha az harf içerir). Bu yüzden "en yüksek
 * IoC"yi değil, eşiği geçen EN KÜÇÜK uzunluğu seçiyoruz.
 */
static size_t choose_key_length(const KeyLengthScore *scores, size_t count)
{
    const double threshold = CRACK_RANDOM_IOC
        + IOC_THRESHOLD_FRACTION * (CRACK_ENGLISH_IOC - CRACK_RANDOM_IOC);
    double best_ioc = 0.0;
    size_t i;

    for (i = 0; i < count; i++) {
        if (scores[i].avg_ioc >= threshold) {
            return scores[i].key_len;
        }
        if (scores[i].avg_ioc > best_ioc) {
            best_ioc = scores[i].avg_ioc;
        }
    }
    /* Yedek plan: en iyiye yeterince yakın olan en küçük uzunluk. */
    for (i = 0; i < count; i++) {
        if (scores[i].avg_ioc >= FALLBACK_RATIO_OF_BEST * best_ioc) {
            return scores[i].key_len;
        }
    }
    return 1;
}

/* ------------------------------------------------------------------ */
/* 2. ADIM: Ki-kare testi ile her anahtar harfi                        */
/* ------------------------------------------------------------------ */

/*
 * KI-KARE (χ²) TESTİ
 *
 * Bir sütunu 'shift' kadar geri kaydırarak çözdüğümüzü varsayalım.
 * Çıkan harf sayımları İngilizceye ne kadar benziyor?
 *
 *           (Gözlenen_i - Beklenen_i)²
 *   χ²  = Σ  -------------------------       (i = A..Z)
 *                  Beklenen_i
 *
 *   Gözlenen_i : çözülmüş sütunda i harfinin sayısı
 *   Beklenen_i : N * (İngilizcede i harfinin frekansı)
 *
 * χ² ne kadar KÜÇÜKSE dağılım İngilizceye o kadar yakındır. 26 kaydırmanın
 * hepsini deneyip en küçük χ² vereni seçeriz; o kaydırma = anahtar harfi.
 *
 * İpucu: Şifreli harf c ise, kaydırma s için düz harf p = (c - s) mod 26.
 * Yani düz harf p'nin sayısı, şifreli sayımlarda (p + s) mod 26 konumundadır.
 */
static double chi_squared_for_shift(const size_t counts[VIG_ALPHABET_SIZE],
                                    size_t total, int shift)
{
    int plain;
    double chi = 0.0;

    for (plain = 0; plain < VIG_ALPHABET_SIZE; plain++) {
        double observed = (double)counts[(plain + shift) % VIG_ALPHABET_SIZE];
        double expected = (double)total * ENGLISH_FREQ_PERCENT[plain] / PERCENT;
        double diff = observed - expected;
        chi += diff * diff / expected;
    }
    return chi;
}

/* Bir sütun için en düşük χ² veren kaydırmayı (0-25) bulur. */
static int best_shift_for_column(const size_t counts[VIG_ALPHABET_SIZE],
                                 size_t total)
{
    int shift;
    int best_shift = 0;
    double best_chi = chi_squared_for_shift(counts, total, 0);

    for (shift = 1; shift < VIG_ALPHABET_SIZE; shift++) {
        double chi = chi_squared_for_shift(counts, total, shift);
        if (chi < best_chi) {
            best_chi = chi;
            best_shift = shift;
        }
    }
    return best_shift;
}

/* Her sütunun kaydırmasını bulup anahtarı oluşturur. */
static char *recover_key(const unsigned char *letters, size_t letter_count,
                         size_t key_len)
{
    size_t column;
    size_t counts[VIG_ALPHABET_SIZE];
    char *key = malloc(key_len + 1);

    if (key == NULL) {
        return NULL;
    }
    for (column = 0; column < key_len; column++) {
        size_t total = count_column(letters, letter_count, key_len,
                                    column, counts);
        key[column] = (char)('A' + best_shift_for_column(counts, total));
    }
    key[key_len] = '\0';
    return key;
}

/* ------------------------------------------------------------------ */
/* Ana fonksiyon                                                       */
/* ------------------------------------------------------------------ */

static KeyLengthScore *score_key_lengths(const unsigned char *letters,
                                         size_t letter_count, size_t max_len)
{
    size_t len;
    KeyLengthScore *scores = malloc(max_len * sizeof(*scores));

    if (scores == NULL) {
        return NULL;
    }
    for (len = 1; len <= max_len; len++) {
        scores[len - 1].key_len = len;
        scores[len - 1].avg_ioc = average_column_ioc(letters, letter_count, len);
    }
    return scores;
}

CrackStatus crack_vigenere(const char *text, size_t len, size_t max_key_len,
                           CrackResult *result)
{
    unsigned char *letters;
    size_t letter_count;
    size_t max_len;

    if (result == NULL || (text == NULL && len > 0)) {
        return CRACK_ERR_NULL_ARGUMENT;
    }
    memset(result, 0, sizeof(*result));
    if (max_key_len == 0 || max_key_len > CRACK_MAX_KEY_LEN_LIMIT) {
        return CRACK_ERR_INVALID_MAX_LEN;
    }

    letter_count = count_letters(text, len);
    if (letter_count < MIN_LETTERS_FOR_IOC) {
        return CRACK_ERR_TOO_FEW_LETTERS;
    }
    letters = extract_letters(text, len, letter_count);
    if (letters == NULL) {
        return CRACK_ERR_NO_MEMORY;
    }

    max_len = effective_max_len(max_key_len, letter_count);
    result->letter_count = letter_count;
    result->score_count = max_len;
    result->scores = score_key_lengths(letters, letter_count, max_len);
    if (result->scores != NULL) {
        result->key_len = choose_key_length(result->scores, max_len);
        result->key = recover_key(letters, letter_count, result->key_len);
    }
    free(letters);

    if (result->scores == NULL || result->key == NULL) {
        crack_result_free(result);
        return CRACK_ERR_NO_MEMORY;
    }
    return CRACK_OK;
}

/*
 * Sıralama ölçütü: IoC büyük olan önce; IoC eşitse kısa uzunluk önce.
 * a, b'den önce gelmeliyse 1 döndürür.
 */
static int ranks_before(const KeyLengthScore *a, const KeyLengthScore *b)
{
    if (a->avg_ioc != b->avg_ioc) {
        return a->avg_ioc > b->avg_ioc;
    }
    return a->key_len < b->key_len;
}

/*
 * Ek bellek ayırmadan "seçerek sıralama": her turda, bir önceki seçilenden
 * sonra gelen elemanlar arasından en iyisini buluruz. Uzunluk sayısı en
 * fazla CRACK_MAX_KEY_LEN_LIMIT olduğu için bu yöntem yeterince hızlıdır.
 */
size_t crack_top_lengths(const CrackResult *result, size_t top,
                         KeyLengthScore *out)
{
    size_t picked;
    size_t i;

    if (result == NULL || out == NULL || result->scores == NULL) {
        return 0;
    }
    for (picked = 0; picked < top && picked < result->score_count; picked++) {
        const KeyLengthScore *best = NULL;
        for (i = 0; i < result->score_count; i++) {
            const KeyLengthScore *candidate = &result->scores[i];
            if (picked > 0 && !ranks_before(&out[picked - 1], candidate)) {
                continue; /* zaten seçildi ya da daha iyi sırada */
            }
            if (best == NULL || ranks_before(candidate, best)) {
                best = candidate;
            }
        }
        if (best == NULL) {
            break; /* olmamalı; yine de güvenlik için */
        }
        out[picked] = *best;
    }
    return picked;
}
