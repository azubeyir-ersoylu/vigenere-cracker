/*
 * io.c - Dosya / standart girdi-çıktı okuma ve yazma.
 *
 * Dosyalar "metin kipinde" ("r" / "w") açılır. Windows'ta bu, satır
 * sonlarının (\r\n <-> \n) stdin/stdout ile aynı şekilde çevrilmesini
 * sağlar; böylece "-i dosya" ile okuyup stdout'a yazmak \r\r\n gibi
 * bozuk satır sonları üretmez. Linux/macOS'ta metin ve ikili kip aynıdır.
 */
#include "io.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

/* İlk ayrılan tampon boyutu; dolunca iki katına çıkarılır. */
#define IO_INITIAL_CAPACITY 4096u
#define IO_GROWTH_FACTOR    2u

const char *io_status_message(IoStatus status)
{
    switch (status) {
    case IO_OK:                return "başarılı";
    case IO_ERR_NULL_ARGUMENT: return "geçersiz (NULL) argüman";
    case IO_ERR_OPEN:          return "dosya açılamadı";
    case IO_ERR_READ:          return "okuma hatası";
    case IO_ERR_WRITE:         return "yazma hatası";
    case IO_ERR_NO_MEMORY:     return "bellek yetersiz";
    case IO_ERR_TOO_LARGE:     return "girdi çok büyük";
    }
    return "bilinmeyen hata";
}

void io_buffer_free(TextBuffer *buffer)
{
    if (buffer == NULL) {
        return;
    }
    free(buffer->data);
    buffer->data = NULL;
    buffer->len = 0;
}

/* Tamponu büyütür. realloc başarısız olursa eski bellek korunur. */
static IoStatus grow_buffer(char **data, size_t *capacity)
{
    size_t new_capacity;
    char *new_data;

    if (*capacity > SIZE_MAX / IO_GROWTH_FACTOR) {
        return IO_ERR_TOO_LARGE; /* çarpma taşar */
    }
    new_capacity = *capacity * IO_GROWTH_FACTOR;
    new_data = realloc(*data, new_capacity);
    if (new_data == NULL) {
        return IO_ERR_NO_MEMORY; /* *data hâlâ geçerli, çağıran serbest bırakır */
    }
    *data = new_data;
    *capacity = new_capacity;
    return IO_OK;
}

/* Açık bir akışın (FILE*) tamamını okur. */
static IoStatus read_stream(FILE *stream, TextBuffer *out)
{
    size_t capacity = IO_INITIAL_CAPACITY;
    size_t len = 0;
    char *data = malloc(capacity);

    if (data == NULL) {
        return IO_ERR_NO_MEMORY;
    }

    for (;;) {
        /* Son bayt '\0' için ayrılır, o yüzden capacity - len - 1. */
        size_t room = capacity - len - 1;
        size_t got;
        IoStatus status;

        if (room == 0) {
            status = grow_buffer(&data, &capacity);
            if (status != IO_OK) {
                free(data);
                return status;
            }
            room = capacity - len - 1;
        }
        got = fread(data + len, 1, room, stream);
        len += got;
        if (got < room) {
            break; /* dosya sonu (EOF) ya da hata */
        }
    }

    if (ferror(stream)) {
        free(data);
        return IO_ERR_READ;
    }
    data[len] = '\0';
    out->data = data;
    out->len = len;
    return IO_OK;
}

IoStatus io_read_all(const char *path, TextBuffer *out)
{
    FILE *stream;
    IoStatus status;

    if (out == NULL) {
        return IO_ERR_NULL_ARGUMENT;
    }
    out->data = NULL;
    out->len = 0;

    if (path == NULL) {
        return read_stream(stdin, out);
    }
    stream = fopen(path, "r");
    if (stream == NULL) {
        return IO_ERR_OPEN;
    }
    status = read_stream(stream, out);
    fclose(stream); /* yalnızca okuduğumuz için kapanış hatası önemsiz */
    return status;
}

IoStatus io_write_all(const char *path, const char *data, size_t len)
{
    FILE *stream;
    int failed;

    if (data == NULL && len > 0) {
        return IO_ERR_NULL_ARGUMENT;
    }
    stream = (path == NULL) ? stdout : fopen(path, "w");
    if (stream == NULL) {
        return IO_ERR_OPEN;
    }

    failed = (len > 0 && fwrite(data, 1, len, stream) != len);

    /* Tampondaki veri ancak fflush/fclose sırasında diske gider;
     * disk dolu gibi hatalar bu adımda ortaya çıkar, o yüzden kontrol ederiz. */
    if (path == NULL) {
        failed |= (fflush(stream) != 0);
    } else {
        failed |= (fclose(stream) != 0);
    }
    return failed ? IO_ERR_WRITE : IO_OK;
}
