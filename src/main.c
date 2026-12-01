/*
 * main.c - Komut satırı arayüzü: argümanları ayrıştırır ve komutu çalıştırır.
 *
 *   vigenere encrypt -k ANAHTAR [-i girdi] [-o cikti]
 *   vigenere decrypt -k ANAHTAR [-i girdi] [-o cikti]
 *   vigenere crack [-i girdi] [-o cikti] [--max-len N] [--top N]
 *   vigenere --help
 */
#include "cracker.h"
#include "io.h"
#include "vigenere.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PROGRAM_NAME "vigenere"

/* Çıkış kodları: 0 başarı, diğerleri hata türünü belirtir. */
enum {
    EXIT_CODE_OK        = 0,
    EXIT_CODE_USAGE     = 2, /* eksik/hatalı argüman */
    EXIT_CODE_IO        = 3, /* dosya okunamadı/yazılamadı */
    EXIT_CODE_BAD_KEY   = 4, /* geçersiz anahtar */
    EXIT_CODE_NO_MEMORY = 5, /* bellek yetersiz */
    EXIT_CODE_CRACK     = 6  /* metin kırılamadı */
};

#define DEFAULT_TOP_COUNT   3u
#define PREVIEW_CHAR_LIMIT  300u
#define IOC_BAR_WIDTH       40   /* IoC tablosundaki çubuğun en geniş hâli */
#define IOC_BAR_MAX_VALUE   0.08 /* çubuğun tam dolduğu IoC değeri       */
#define DECIMAL_BASE        10

typedef enum {
    COMMAND_NONE,
    COMMAND_ENCRYPT,
    COMMAND_DECRYPT,
    COMMAND_CRACK,
    COMMAND_HELP
} Command;

typedef struct {
    Command command;
    const char *key;
    const char *input_path;   /* NULL -> stdin  */
    const char *output_path;  /* NULL -> stdout */
    size_t max_key_len;
    size_t top_count;
    int max_len_given;
    int top_given;
} Options;

/* ------------------------------------------------------------------ */
/* Yardım ve hata mesajları                                            */
/* ------------------------------------------------------------------ */

static void print_usage(FILE *stream)
{
    fprintf(stream,
        "Kullanım:\n"
        "  " PROGRAM_NAME " encrypt -k ANAHTAR [-i girdi.txt] [-o cikti.txt]\n"
        "  " PROGRAM_NAME " decrypt -k ANAHTAR [-i girdi.txt] [-o cikti.txt]\n"
        "  " PROGRAM_NAME " crack [-i sifreli.txt] [-o cozulmus.txt]"
        " [--max-len N] [--top N]\n"
        "  " PROGRAM_NAME " --help\n"
        "\n"
        "Seçenekler:\n"
        "  -k, --key ANAHTAR  Yalnızca A-Z harflerinden oluşan anahtar"
        " (büyük/küçük harf fark etmez)\n"
        "  -i, --input DOSYA  Girdi dosyası (verilmezse stdin)\n"
        "  -o, --output DOSYA Çıktı dosyası (verilmezse stdout)\n"
        "  --max-len N        crack: denenecek en büyük anahtar uzunluğu"
        " (varsayılan %u, en fazla %u)\n"
        "  --top N            crack: gösterilecek en olası uzunluk sayısı"
        " (varsayılan %u)\n"
        "  -h, --help         Bu yardımı gösterir\n"
        "\n"
        "Yalnızca A-Z / a-z harfleri şifrelenir; diğer karakterler aynen kalır.\n"
        "crack raporu, -o verilmişse stdout'a, verilmemişse stderr'e yazılır\n"
        "(böylece stdout'taki çözülmüş metinle karışmaz).\n",
        CRACK_DEFAULT_MAX_KEY_LEN, CRACK_MAX_KEY_LEN_LIMIT, DEFAULT_TOP_COUNT);
}

static void print_error(const char *message, const char *detail)
{
    if (detail != NULL) {
        fprintf(stderr, PROGRAM_NAME ": hata: %s: %s\n", message, detail);
    } else {
        fprintf(stderr, PROGRAM_NAME ": hata: %s\n", message);
    }
}

static int usage_error(const char *message, const char *detail)
{
    print_error(message, detail);
    fprintf(stderr, "Yardım için: " PROGRAM_NAME " --help\n");
    return EXIT_CODE_USAGE;
}

/* ------------------------------------------------------------------ */
/* Argüman ayrıştırma                                                  */
/* ------------------------------------------------------------------ */

static Command parse_command(const char *word)
{
    if (strcmp(word, "encrypt") == 0) return COMMAND_ENCRYPT;
    if (strcmp(word, "decrypt") == 0) return COMMAND_DECRYPT;
    if (strcmp(word, "crack") == 0)   return COMMAND_CRACK;
    if (strcmp(word, "--help") == 0 || strcmp(word, "-h") == 0
        || strcmp(word, "help") == 0) {
        return COMMAND_HELP;
    }
    return COMMAND_NONE;
}

static int is_option(const char *arg, const char *short_name,
                     const char *long_name)
{
    return (short_name != NULL && strcmp(arg, short_name) == 0)
        || (long_name != NULL && strcmp(arg, long_name) == 0);
}

/*
 * Pozitif bir tam sayıyı ayrıştırır ve [min, max] aralığında olduğunu
 * kontrol eder. Başarılıysa 1 döndürür.
 * strtoul "-5" gibi negatif sayıları da kabul ettiği için ilk karakterin
 * rakam olmasını ayrıca şart koşuyoruz.
 */
static int parse_size(const char *text, size_t min, size_t max, size_t *out)
{
    char *end = NULL;
    unsigned long value;

    if (text[0] < '0' || text[0] > '9') {
        return 0;
    }
    errno = 0;
    value = strtoul(text, &end, DECIMAL_BASE);
    if (errno != 0 || *end != '\0' || value < min || value > max) {
        return 0;
    }
    *out = (size_t)value;
    return 1;
}

/* "-k" gibi bir seçenek mi? (tek başına "-" seçenek sayılmaz) */
static int looks_like_option(const char *arg)
{
    return arg[0] == '-' && arg[1] != '\0';
}

/*
 * "-k ANAHTAR" gibi değer isteyen seçeneğin değerini alır.
 * "encrypt -k -i dosya.txt" gibi bir yazım hatasında "-i"yi anahtar
 * sanmamak için, seçeneğe benzeyen değerleri reddederiz.
 */
static int take_value(int argc, char **argv, int *index, const char **value)
{
    if (*index + 1 >= argc || looks_like_option(argv[*index + 1])) {
        return usage_error("seçenek bir değer bekliyor", argv[*index]);
    }
    *index += 1;
    *value = argv[*index];
    return EXIT_CODE_OK;
}

static int parse_number_option(const char *name, const char *text,
                               size_t max, size_t *out)
{
    char message[128];

    if (!parse_size(text, 1, max, out)) {
        sprintf(message, "%s için 1 ile %lu arasında bir tam sayı girin",
                name, (unsigned long)max);
        return usage_error(message, text);
    }
    return EXIT_CODE_OK;
}

/* Tek bir seçeneği (argv[*index]) işler. */
static int parse_one_option(int argc, char **argv, int *index, Options *opts)
{
    const char *arg = argv[*index];
    const char *value = NULL;
    int status;

    if (is_option(arg, "-h", "--help")) {
        opts->command = COMMAND_HELP;
        return EXIT_CODE_OK;
    }
    if (is_option(arg, "-k", "--key")) {
        return take_value(argc, argv, index, &opts->key);
    }
    if (is_option(arg, "-i", "--input")) {
        return take_value(argc, argv, index, &opts->input_path);
    }
    if (is_option(arg, "-o", "--output")) {
        return take_value(argc, argv, index, &opts->output_path);
    }
    if (is_option(arg, NULL, "--max-len")) {
        status = take_value(argc, argv, index, &value);
        opts->max_len_given = 1;
        return status != EXIT_CODE_OK ? status
            : parse_number_option("--max-len", value,
                                  CRACK_MAX_KEY_LEN_LIMIT, &opts->max_key_len);
    }
    if (is_option(arg, NULL, "--top")) {
        status = take_value(argc, argv, index, &value);
        opts->top_given = 1;
        return status != EXIT_CODE_OK ? status
            : parse_number_option("--top", value,
                                  CRACK_MAX_KEY_LEN_LIMIT, &opts->top_count);
    }
    return usage_error("bilinmeyen seçenek ya da fazladan argüman", arg);
}

/* Komuta uymayan / eksik seçenekleri yakalar. */
static int validate_options(const Options *opts)
{
    int is_cipher = opts->command == COMMAND_ENCRYPT
                 || opts->command == COMMAND_DECRYPT;

    if (opts->command == COMMAND_HELP) {
        return EXIT_CODE_OK;
    }
    if (is_cipher && opts->key == NULL) {
        return usage_error("bu komut için anahtar gerekli (-k ANAHTAR)", NULL);
    }
    if (is_cipher && (opts->max_len_given || opts->top_given)) {
        return usage_error("--max-len ve --top yalnızca crack komutunda "
                           "kullanılabilir", NULL);
    }
    if (opts->command == COMMAND_CRACK && opts->key != NULL) {
        return usage_error("crack komutu anahtar almaz; anahtarı kendisi bulur",
                           NULL);
    }
    return EXIT_CODE_OK;
}

static int parse_arguments(int argc, char **argv, Options *opts)
{
    int i;
    int status;

    memset(opts, 0, sizeof(*opts));
    opts->max_key_len = CRACK_DEFAULT_MAX_KEY_LEN;
    opts->top_count = DEFAULT_TOP_COUNT;

    if (argc < 2) {
        return usage_error("komut belirtilmedi", NULL);
    }
    opts->command = parse_command(argv[1]);
    if (opts->command == COMMAND_NONE) {
        return usage_error("bilinmeyen komut", argv[1]);
    }
    if (opts->command == COMMAND_HELP) {
        return EXIT_CODE_OK;
    }
    for (i = 2; i < argc; i++) {
        status = parse_one_option(argc, argv, &i, opts);
        if (status != EXIT_CODE_OK) {
            return status;
        }
    }
    return validate_options(opts);
}

/* ------------------------------------------------------------------ */
/* Girdi / çıktı yardımcıları                                          */
/* ------------------------------------------------------------------ */

static int report_io_error(IoStatus status, const char *path, int reading)
{
    const char *name = path != NULL ? path : (reading ? "stdin" : "stdout");
    char message[256];

    if (status == IO_ERR_NO_MEMORY) {
        print_error("bellek yetersiz", name);
        return EXIT_CODE_NO_MEMORY;
    }
    if (status == IO_ERR_OPEN && errno != 0) {
        sprintf(message, "'%.200s' açılamadı", name);
        print_error(message, strerror(errno));
    } else {
        sprintf(message, "'%.200s'", name);
        print_error(message, io_status_message(status));
    }
    return EXIT_CODE_IO;
}

static int read_input(const char *path, TextBuffer *buffer)
{
    IoStatus status;

    errno = 0;
    status = io_read_all(path, buffer);
    return status == IO_OK ? EXIT_CODE_OK : report_io_error(status, path, 1);
}

static int write_output(const char *path, const char *data, size_t len)
{
    IoStatus status;

    errno = 0;
    status = io_write_all(path, data, len);
    return status == IO_OK ? EXIT_CODE_OK : report_io_error(status, path, 0);
}

/* ------------------------------------------------------------------ */
/* encrypt / decrypt                                                   */
/* ------------------------------------------------------------------ */

static int check_key(const char *key)
{
    size_t bad_pos = 0;
    char detail[128];
    VigStatus status = vig_validate_key(key, &bad_pos);

    if (status == VIG_OK) {
        return EXIT_CODE_OK;
    }
    if (status == VIG_ERR_INVALID_KEY) {
        sprintf(detail, "%lu. karakter A-Z harfi değil",
                (unsigned long)(bad_pos + 1));
        print_error(vig_status_message(status), detail);
    } else {
        print_error(vig_status_message(status), NULL);
    }
    return EXIT_CODE_BAD_KEY;
}

static int run_cipher(const Options *opts)
{
    TextBuffer buffer;
    int status;

    /* Anahtarı girdiyi okumadan önce kontrol et: kullanıcı stdin'e
     * uzun bir metin yazdıktan sonra hata almasın. */
    status = check_key(opts->key);
    if (status != EXIT_CODE_OK) {
        return status;
    }
    status = read_input(opts->input_path, &buffer);
    if (status != EXIT_CODE_OK) {
        return status;
    }
    if (opts->command == COMMAND_ENCRYPT) {
        vig_encrypt(buffer.data, buffer.len, opts->key);
    } else {
        vig_decrypt(buffer.data, buffer.len, opts->key);
    }
    status = write_output(opts->output_path, buffer.data, buffer.len);
    io_buffer_free(&buffer);
    return status;
}

/* ------------------------------------------------------------------ */
/* crack raporu                                                        */
/* ------------------------------------------------------------------ */

static void print_ioc_bar(FILE *out, double ioc)
{
    int width = (int)(ioc / IOC_BAR_MAX_VALUE * IOC_BAR_WIDTH + 0.5);
    int i;

    if (width > IOC_BAR_WIDTH) {
        width = IOC_BAR_WIDTH;
    }
    for (i = 0; i < width; i++) {
        fputc('#', out);
    }
}

static void print_ioc_table(FILE *out, const CrackResult *result)
{
    size_t i;

    fprintf(out, "\nIoC tablosu (İngilizce ~%.3f, rastgele ~%.3f):\n",
            CRACK_ENGLISH_IOC, CRACK_RANDOM_IOC);
    fprintf(out, "  Uzunluk  Ort. IoC\n");
    for (i = 0; i < result->score_count; i++) {
        const KeyLengthScore *s = &result->scores[i];
        fprintf(out, "  %7lu  %.4f  ", (unsigned long)s->key_len, s->avg_ioc);
        print_ioc_bar(out, s->avg_ioc);
        if (s->key_len == result->key_len) {
            fprintf(out, "  <- seçilen");
        }
        fputc('\n', out);
    }
}

static void print_top_lengths(FILE *out, const CrackResult *result,
                              size_t top)
{
    KeyLengthScore best[CRACK_MAX_KEY_LEN_LIMIT];
    size_t count = crack_top_lengths(result, top, best);
    size_t i;

    fprintf(out, "\nEn olası %lu anahtar uzunluğu (IoC'ye göre):\n",
            (unsigned long)count);
    for (i = 0; i < count; i++) {
        fprintf(out, "  %lu. uzunluk %2lu  IoC = %.4f\n", (unsigned long)(i + 1),
                (unsigned long)best[i].key_len, best[i].avg_ioc);
    }
    fprintf(out, "  (Not: gerçek uzunluğun katları da yüksek IoC verir; "
                 "eşiği geçen EN KÜÇÜK uzunluk seçilir.)\n");
}

/*
 * Metnin ilk PREVIEW_CHAR_LIMIT baytını yazdırır. Kesme noktası bir UTF-8
 * karakterinin ortasına denk gelirse (ör. 'ş' 2 bayttır), karakteri
 * bölmemek için geriye doğru karakter başına kadar çekiliriz.
 * UTF-8'de devam baytları 10xxxxxx biçimindedir (0x80-0xBF).
 */
#define UTF8_CONTINUATION_MASK 0xC0u
#define UTF8_CONTINUATION_BITS 0x80u

static void print_preview(FILE *out, const char *text, size_t len)
{
    size_t cut = len < PREVIEW_CHAR_LIMIT ? len : PREVIEW_CHAR_LIMIT;

    while (cut > 0 && cut < len
           && (((unsigned char)text[cut]) & UTF8_CONTINUATION_MASK)
               == UTF8_CONTINUATION_BITS) {
        cut--;
    }
    fprintf(out, "\nÇözülmüş metnin ilk %u karakteri:\n", PREVIEW_CHAR_LIMIT);
    fprintf(out, "----------------------------------------\n");
    fwrite(text, 1, cut, out);
    fprintf(out, "%s\n----------------------------------------\n",
            cut < len ? "..." : "");
}

static void print_crack_report(FILE *out, const CrackResult *result,
                               const Options *opts, const char *plaintext,
                               size_t plaintext_len)
{
    fprintf(out, "Analiz edilen harf sayısı: %lu\n",
            (unsigned long)result->letter_count);
    if (result->score_count < opts->max_key_len) {
        fprintf(out, "Not: metin kısa olduğu için en fazla %lu uzunluk "
                "denendi (her sütuna en az birkaç harf düşmeli).\n",
                (unsigned long)result->score_count);
    }
    print_ioc_table(out, result);
    print_top_lengths(out, result, opts->top_count);
    fprintf(out, "\nBulunan anahtar uzunluğu: %lu\n",
            (unsigned long)result->key_len);
    fprintf(out, "Bulunan anahtar: %s\n", result->key);
    print_preview(out, plaintext, plaintext_len);
}

static void warn_if_short(const CrackResult *result)
{
    if (result->letter_count < CRACK_MIN_RELIABLE_LETTERS) {
        fprintf(stderr, PROGRAM_NAME ": uyarı: metin yalnızca %lu harf "
                "içeriyor; %u harften kısa metinlerde sonuç güvenilir "
                "olmayabilir.\n", (unsigned long)result->letter_count,
                CRACK_MIN_RELIABLE_LETTERS);
    }
}

static int run_crack(const Options *opts)
{
    TextBuffer buffer;
    CrackResult result;
    CrackStatus crack_status;
    int status;
    /* -o varsa stdout boştadır, rapor oraya; yoksa stdout çözülmüş metne ait. */
    FILE *report = opts->output_path != NULL ? stdout : stderr;

    status = read_input(opts->input_path, &buffer);
    if (status != EXIT_CODE_OK) {
        return status;
    }
    crack_status = crack_vigenere(buffer.data, buffer.len,
                                  opts->max_key_len, &result);
    if (crack_status != CRACK_OK) {
        print_error("metin kırılamadı", crack_status_message(crack_status));
        io_buffer_free(&buffer);
        return crack_status == CRACK_ERR_NO_MEMORY ? EXIT_CODE_NO_MEMORY
                                                   : EXIT_CODE_CRACK;
    }

    warn_if_short(&result);
    vig_decrypt(buffer.data, buffer.len, result.key);
    print_crack_report(report, &result, opts, buffer.data, buffer.len);
    fflush(report);
    status = write_output(opts->output_path, buffer.data, buffer.len);

    crack_result_free(&result);
    io_buffer_free(&buffer);
    return status;
}

/* ------------------------------------------------------------------ */

int main(int argc, char **argv)
{
    Options opts;
    int status = parse_arguments(argc, argv, &opts);

    if (status != EXIT_CODE_OK) {
        return status;
    }
    switch (opts.command) {
    case COMMAND_HELP:
        print_usage(stdout);
        return EXIT_CODE_OK;
    case COMMAND_ENCRYPT:
    case COMMAND_DECRYPT:
        return run_cipher(&opts);
    case COMMAND_CRACK:
        return run_crack(&opts);
    case COMMAND_NONE:
        break;
    }
    return EXIT_CODE_USAGE;
}
