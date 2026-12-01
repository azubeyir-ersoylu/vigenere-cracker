/*
 * io.h - Dosya / standart girdi-çıktı okuma ve yazma.
 *
 * Girdinin boyutu önceden bilinmediği için okuma, gerektikçe büyüyen
 * dinamik bir tampon (buffer) ile yapılır; dosya boyutu sınırı yoktur.
 */
#ifndef IO_H
#define IO_H

#include <stddef.h>

typedef enum {
    IO_OK = 0,
    IO_ERR_NULL_ARGUMENT,
    IO_ERR_OPEN,        /* dosya açılamadı (yok, izin yok...) */
    IO_ERR_READ,        /* okuma sırasında hata               */
    IO_ERR_WRITE,       /* yazma sırasında hata               */
    IO_ERR_NO_MEMORY,   /* malloc/realloc başarısız           */
    IO_ERR_TOO_LARGE    /* tampon boyutu size_t sınırını aşar */
} IoStatus;

/* Okunan metin: data her zaman '\0' ile biter, len bu '\0'ı saymaz. */
typedef struct {
    char *data;
    size_t len;
} TextBuffer;

const char *io_status_message(IoStatus status);

/*
 * path dosyasının tamamını okur; path NULL ise stdin'den okur.
 * Başarılı olursa out->data, io_buffer_free ile serbest bırakılmalıdır.
 * Hata durumunda out boş (data == NULL) bırakılır.
 */
IoStatus io_read_all(const char *path, TextBuffer *out);

/* data'nın ilk len baytını path dosyasına yazar; path NULL ise stdout'a. */
IoStatus io_write_all(const char *path, const char *data, size_t len);

/* Tamponun belleğini serbest bırakır ve onu boş duruma getirir. */
void io_buffer_free(TextBuffer *buffer);

#endif /* IO_H */
