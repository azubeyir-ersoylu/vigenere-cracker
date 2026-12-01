/*
 * test.c - Vigenère aracı için birim testleri.
 *
 * Harici bir test kütüphanesi kullanmıyoruz: her kontrol CHECK makrosuyla
 * yapılır, sonucu GEÇTİ / KALDI olarak yazdırılır. Herhangi bir test
 * kalırsa program 1 ile çıkar; böylece "make test" de başarısız olur.
 */
#include "cracker.h"
#include "vigenere.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int tests_run = 0;
static int tests_failed = 0;

#define CHECK(name, condition)                                     \
    do {                                                           \
        tests_run++;                                               \
        if (condition) {                                           \
            printf("[GEÇTİ] %s\n", name);                          \
        } else {                                                   \
            tests_failed++;                                        \
            printf("[KALDI] %s  (%s:%d)\n", name, __FILE__, __LINE__); \
        }                                                          \
    } while (0)

/* Kırma testlerinde kullanılan, bu proje için yazılmış özgün metin. */
static const char LONG_ENGLISH_TEXT[] =
    "Every morning the old baker opened his shop before the sun had climbed "
    "over the hills. He believed that bread, like trust, could not be rushed. "
    "The dough needed time to rest and rise, and the oven needed time to warm "
    "its stones evenly. Children from the village often stopped at his window "
    "on their way to school, pressing their noses against the glass and "
    "watching the loaves turn golden. He would wave at them and sometimes hand "
    "out small rolls that had come out a little uneven. Nobody in the village "
    "could remember a single day when the shop had stayed closed, not even "
    "during the great storm that knocked down the bridge and flooded the "
    "lower fields. On that day he carried sacks of flour up the stairs to keep "
    "them dry and baked by the light of two oil lamps. People came through the "
    "rain with buckets and blankets, and he fed every one of them without "
    "asking for a coin. Years later, when his hands began to shake, a young "
    "woman named Clara asked if she could learn the trade. He was doubtful at "
    "first, because the work was hard and the hours were long, but she arrived "
    "at four every morning for a whole winter without complaint. She learned "
    "how to read the dough with her fingertips, how to listen for the hollow "
    "sound of a finished loaf, and how to adjust the recipe when the air was "
    "damp. By spring she was baking on her own while he sat by the door and "
    "talked with the customers. He told her that the secret of good bread was "
    "not in the flour or the water or even the fire, but in paying attention "
    "to small things that most people ignore. When he finally retired, the "
    "village held a quiet celebration in the square. Clara baked a round loaf "
    "as wide as a cart wheel and shared it with everyone who came. The old man "
    "tasted a piece, closed his eyes for a long moment, and then smiled. He "
    "said that it was better than anything he had ever made, and for once "
    "nobody believed he was only being kind. The shop still opens before "
    "sunrise today, and the children still stop at the window on their way to "
    "school, watching the loaves turn golden in the warm light of the oven.";

/* Bir metni anahtarla şifreler, tekrar çözer ve orijinalle karşılaştırır. */
static int roundtrip_ok(const char *original, const char *key)
{
    size_t len = strlen(original);
    char *copy = malloc(len + 1);
    int changed;
    int restored;

    if (copy == NULL) {
        return 0;
    }
    memcpy(copy, original, len + 1);
    vig_encrypt(copy, len, key);
    changed = strcmp(copy, original) != 0;
    vig_decrypt(copy, len, key);
    restored = strcmp(copy, original) == 0;
    free(copy);
    return changed && restored;
}

/* Metni verilen anahtarla şifreler, sonra crack ile bulunan anahtarı döndürür. */
static int crack_finds_key(const char *plain, const char *key)
{
    size_t len = strlen(plain);
    char *cipher = malloc(len + 1);
    CrackResult result;
    int found = 0;

    if (cipher == NULL) {
        return 0;
    }
    memcpy(cipher, plain, len + 1);
    vig_encrypt(cipher, len, key);
    if (crack_vigenere(cipher, len, CRACK_DEFAULT_MAX_KEY_LEN, &result)
        == CRACK_OK) {
        found = strcmp(result.key, key) == 0;
        if (!found) {
            printf("        beklenen anahtar %s, bulunan %s\n", key, result.key);
        }
        crack_result_free(&result);
    }
    free(cipher);
    return found;
}

static void test_known_vector(void)
{
    char text[] = "ATTACK AT DAWN";
    char lower[] = "attack at dawn";

    vig_encrypt(text, strlen(text), "LEMON");
    CHECK("bilinen örnek: ATTACK AT DAWN + LEMON = LXFOPV EF RNHR",
          strcmp(text, "LXFOPV EF RNHR") == 0);

    vig_encrypt(lower, strlen(lower), "lemon");
    CHECK("küçük harf korunur ve küçük harfli anahtar aynı sonucu verir",
          strcmp(lower, "lxfopv ef rnhr") == 0);
}

static void test_roundtrip(void)
{
    const char *mixed =
        "Hello, World! The Quick Brown Fox (no. 42) jumps...\n"
        "\tSecond line; with \"quotes\" & symbols #@$%.\r\n"
        "T\xC3\xBCrk\xC3\xA7" "e: \xC3\xA7\xC4\x9F\xC4\xB1\xC3\xB6\xC5\x9F\xC3\xBC"
        " \xC4\xB0stanbul\n";

    CHECK("şifrele + çöz = orijinal (büyük/küçük harf, noktalama, UTF-8)",
          roundtrip_ok(mixed, "Secret"));
    CHECK("şifrele + çöz = orijinal (uzun metin, 12 harflik anahtar)",
          roundtrip_ok(LONG_ENGLISH_TEXT, "LIGHTHOUSEKX"));
    CHECK("şifrele + çöz = orijinal (metinden uzun anahtar)",
          roundtrip_ok("Short text.", "AVERYLONGKEYTHATISLONGERTHANTEXT"));
}

static void test_non_letters_do_not_advance_key(void)
{
    char spaced[] = "A A";
    char punctuated[] = "a1,b2-c3 d!";
    char turkish[] = "A\xC5\x9F" "A"; /* "AşA": ş iki bayttır ve harf sayılmaz */
    char empty[] = "";

    vig_encrypt(spaced, strlen(spaced), "BC");
    CHECK("boşluk anahtarı ilerletmez (\"A A\" + BC = \"B C\")",
          strcmp(spaced, "B C") == 0);

    vig_encrypt(punctuated, strlen(punctuated), "BCDE");
    CHECK("rakam ve noktalama aynen kalır, anahtarı ilerletmez",
          strcmp(punctuated, "b1,d2-f3 h!") == 0);

    vig_encrypt(turkish, strlen(turkish), "BC");
    CHECK("Türkçe karakterler aynen kalır, anahtarı ilerletmez",
          strcmp(turkish, "B\xC5\x9F" "C") == 0);

    CHECK("boş metin sorunsuz işlenir",
          vig_encrypt(empty, 0, "KEY") == VIG_OK && empty[0] == '\0');
}

static void test_invalid_keys(void)
{
    char text[] = "Hello";
    size_t bad_pos = 0;

    CHECK("boş anahtar reddedilir",
          vig_encrypt(text, strlen(text), "") == VIG_ERR_EMPTY_KEY);
    CHECK("NULL anahtar reddedilir",
          vig_encrypt(text, strlen(text), NULL) == VIG_ERR_NULL_ARGUMENT);
    CHECK("rakam içeren anahtar reddedilir (AB1)",
          vig_validate_key("AB1", &bad_pos) == VIG_ERR_INVALID_KEY
          && bad_pos == 2);
    CHECK("boşluk içeren anahtar reddedilir (KEY WORD)",
          vig_decrypt(text, strlen(text), "KEY WORD") == VIG_ERR_INVALID_KEY);
    CHECK("Türkçe harf içeren anahtar reddedilir (ŞİFRE)",
          vig_validate_key("\xC5\x9F\xC4\xB0" "FRE", NULL)
          == VIG_ERR_INVALID_KEY);
    CHECK("reddedilen anahtar metni değiştirmez", strcmp(text, "Hello") == 0);
    CHECK("geçerli anahtar kabul edilir (MiXeD)",
          vig_validate_key("MiXeD", NULL) == VIG_OK);
}

static void test_index_of_coincidence(void)
{
    size_t all_same[VIG_ALPHABET_SIZE] = {0};
    size_t uniform[VIG_ALPHABET_SIZE];
    size_t i;

    all_same[0] = 10; /* "AAAAAAAAAA": iki harf her zaman aynı -> IoC = 1 */
    for (i = 0; i < VIG_ALPHABET_SIZE; i++) {
        uniform[i] = 1; /* her harf bir kez: hiç aynı çift yok -> IoC = 0 */
    }
    CHECK("IoC: tek harften oluşan metin = 1.0",
          crack_index_of_coincidence(all_same, 10) == 1.0);
    CHECK("IoC: her harf bir kez = 0.0",
          crack_index_of_coincidence(uniform, VIG_ALPHABET_SIZE) == 0.0);
}

static void test_crack_finds_keys(void)
{
    CHECK("crack 3 harflik anahtarı bulur (SUN)",
          crack_finds_key(LONG_ENGLISH_TEXT, "SUN"));
    CHECK("crack 5 harflik anahtarı bulur (BREAD)",
          crack_finds_key(LONG_ENGLISH_TEXT, "BREAD"));
    CHECK("crack 8 harflik anahtarı bulur (VILLAGER)",
          crack_finds_key(LONG_ENGLISH_TEXT, "VILLAGER"));
    CHECK("crack 12 harflik anahtarı bulur (CRYPTOGRAPHY)",
          crack_finds_key(LONG_ENGLISH_TEXT, "CRYPTOGRAPHY"));
}

static void test_crack_edge_cases(void)
{
    CrackResult result;
    const char *digits = "1234567890 !?\n";

    CHECK("crack: harf içermeyen metin reddedilir",
          crack_vigenere(digits, strlen(digits), CRACK_DEFAULT_MAX_KEY_LEN,
                         &result) == CRACK_ERR_TOO_FEW_LETTERS);
    CHECK("crack: boş metin reddedilir",
          crack_vigenere("", 0, CRACK_DEFAULT_MAX_KEY_LEN, &result)
          == CRACK_ERR_TOO_FEW_LETTERS);
    CHECK("crack: max-len = 0 reddedilir",
          crack_vigenere(LONG_ENGLISH_TEXT, strlen(LONG_ENGLISH_TEXT), 0,
                         &result) == CRACK_ERR_INVALID_MAX_LEN);

    if (crack_vigenere("Hi there", 8, CRACK_DEFAULT_MAX_KEY_LEN, &result)
        == CRACK_OK) {
        CHECK("crack: çok kısa metinde denenen uzunluk sınırlanır",
              result.score_count == 1 && result.key_len == 1);
        crack_result_free(&result);
    } else {
        CHECK("crack: çok kısa metin yine de analiz edilir", 0);
    }
}

static void test_top_lengths(void)
{
    size_t len = strlen(LONG_ENGLISH_TEXT);
    char *cipher = malloc(len + 1);
    CrackResult result;
    KeyLengthScore top[3];
    size_t count = 0;
    int sorted = 0;
    int is_multiple = 0;

    if (cipher != NULL) {
        memcpy(cipher, LONG_ENGLISH_TEXT, len + 1);
        vig_encrypt(cipher, len, "BREAD");
        if (crack_vigenere(cipher, len, CRACK_DEFAULT_MAX_KEY_LEN, &result)
            == CRACK_OK) {
            count = crack_top_lengths(&result, 3, top);
            sorted = count == 3 && top[0].avg_ioc >= top[1].avg_ioc
                     && top[1].avg_ioc >= top[2].avg_ioc;
            /* En yüksek IoC'liler gerçek uzunluğun (5) katları olmalı. */
            is_multiple = count == 3 && top[0].key_len % 5 == 0
                          && top[1].key_len % 5 == 0
                          && top[2].key_len % 5 == 0;
            crack_result_free(&result);
        }
    }
    free(cipher);
    CHECK("--top: en olası uzunluklar IoC'ye göre sıralı", sorted);
    CHECK("--top: en yüksek IoC'ler gerçek uzunluğun katları (5, 10, 15...)",
          is_multiple);
}

int main(void)
{
    printf("Vigenère birim testleri\n");
    printf("=======================\n");

    test_known_vector();
    test_roundtrip();
    test_non_letters_do_not_advance_key();
    test_invalid_keys();
    test_index_of_coincidence();
    test_crack_finds_keys();
    test_crack_edge_cases();
    test_top_lengths();

    printf("-----------------------\n");
    printf("Toplam: %d, geçen: %d, kalan: %d\n",
           tests_run, tests_run - tests_failed, tests_failed);
    printf("%s\n", tests_failed == 0 ? "SONUÇ: GEÇTİ" : "SONUÇ: KALDI");
    return tests_failed == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
