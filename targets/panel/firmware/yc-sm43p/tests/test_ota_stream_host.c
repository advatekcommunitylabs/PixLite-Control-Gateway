#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "esp_err.h"

typedef struct { uint32_t address, size; } esp_partition_t;
typedef struct { uint32_t offset, size; } esp_partition_pos_t;
typedef struct { uint32_t image_len; } esp_image_metadata_t;
typedef unsigned esp_ota_handle_t;
typedef struct { uint8_t block[4096]; } ets_secure_boot_signature_t;
int esp_secure_boot_verify_sbv2_signature_block(const ets_secure_boot_signature_t *, const uint8_t *, uint8_t *);
enum { ESP_ERR_OTA_VALIDATE_FAILED = 100, OTA_WITH_SEQUENTIAL_WRITES = 0xfffffffeU };
int esp_ota_begin(const esp_partition_t *, size_t, esp_ota_handle_t *);
int esp_ota_write(esp_ota_handle_t, const void *, size_t);
int esp_ota_abort(esp_ota_handle_t);
int esp_ota_end(esp_ota_handle_t);
int esp_image_get_metadata(const esp_partition_pos_t *, esp_image_metadata_t *);
int esp_partition_read(const esp_partition_t *, size_t, void *, size_t);
const esp_partition_t *esp_ota_get_running_partition(void);
const esp_partition_t *esp_ota_get_next_update_partition(const esp_partition_t *);
int esp_ota_set_boot_partition(const esp_partition_t *);
typedef struct { uint8_t bytes[32]; size_t offset; } mbedtls_sha256_context;
void mbedtls_sha256_init(mbedtls_sha256_context *);
int mbedtls_sha256_starts(mbedtls_sha256_context *, int);
int mbedtls_sha256_update(mbedtls_sha256_context *, const uint8_t *, size_t);
int mbedtls_sha256_finish(mbedtls_sha256_context *, uint8_t *);
void mbedtls_sha256_free(mbedtls_sha256_context *);
#include "../main/ota_stream.c"
#include "../main/ota_slot.c"

enum { IMAGE_BYTES = 3 * OTA_RELEASE_SECTOR_BYTES };
static const esp_partition_t inactive = {0x520000, OTA_RELEASE_SLOT_BYTES}, other = {0x20000, OTA_RELEASE_SLOT_BYTES};
static uint8_t image[IMAGE_BYTES];
static bool change_slot;
static unsigned plans;

ota_release_result_t ota_release_plan(const uint8_t *prefix, size_t prefix_size, size_t size,
                                      ota_release_plan_t *plan)
{
    ++plans;
    assert(prefix_size == OTA_RELEASE_PREFIX_BYTES && size == IMAGE_BYTES);
    assert(memcmp(prefix, image, prefix_size) == 0);
    if (prefix[0] != 0xe9) return OTA_RELEASE_IMAGE;
    *plan = (ota_release_plan_t){change_slot && plans == 2 ? &other : &inactive, 2};
    return OTA_RELEASE_OK;
}

typedef struct {
    size_t consumed, written, read_limit, revoke_at, fail_write_at;
    unsigned begins, verifies, aborts;
    bool denied, open, fail_begin, fail_verify, revoke_on_verify, oversize_read;
} fixture_t;

static bool authorized(void *context)
{
    fixture_t *f = context;
    return !f->denied && f->consumed < f->revoke_at;
}

static int read_fragment(void *context, uint8_t *data, size_t capacity)
{
    fixture_t *f = context;
    assert(authorized(f) && capacity > 0 && capacity <= IMAGE_BYTES - f->consumed);
    if (f->oversize_read) return (int)capacity + 1;
    if (f->consumed == f->read_limit) return 0;
    size_t count = capacity > 173 ? 173 : capacity;
    if (count > f->read_limit - f->consumed) count = f->read_limit - f->consumed;
    memcpy(data, image + f->consumed, count);
    f->consumed += count;
    return (int)count;
}

static bool begin(void *context, const ota_release_plan_t *plan, size_t size)
{
    fixture_t *f = context;
    assert(!f->open && authorized(f) && f->consumed == OTA_RELEASE_SECTOR_BYTES && plans == 1);
    assert(plan->partition == &inactive && plan->release == 2 && size == IMAGE_BYTES);
    ++f->begins;
    f->open = !f->fail_begin;
    return f->open;
}

static bool write_sector(void *context, const uint8_t *data, size_t size)
{
    fixture_t *f = context;
    assert(f->open && authorized(f) && size == OTA_RELEASE_SECTOR_BYTES);
    assert(f->consumed == f->written + size && memcmp(data, image + f->written, size) == 0);
    if (f->written == f->fail_write_at) return false;
    f->written += size;
    return true;
}

static bool verify(void *context)
{
    fixture_t *f = context;
    assert(f->open && authorized(f) && f->written == IMAGE_BYTES);
    ++f->verifies;
    f->open = false;
    f->denied = f->revoke_on_verify;
    return !f->fail_verify;
}

static void abort_upload(void *context)
{
    fixture_t *f = context;
    assert(f->open);
    f->open = false;
    ++f->aborts;
}

static fixture_t fresh(void)
{
    return (fixture_t){.read_limit = IMAGE_BYTES, .revoke_at = SIZE_MAX, .fail_write_at = SIZE_MAX};
}

static void check(fixture_t *f, size_t size, ota_stream_result_t expected,
                  unsigned begins, unsigned verifies, unsigned aborts)
{
    plans = 0;
    ota_stream_io_t io = {f, authorized, read_fragment, begin, write_sector, verify, abort_upload};
    ota_release_plan_t staged = {&other, 100};
    assert(ota_stream_stage(&io, size, &staged) == expected);
    assert(!f->open && f->begins == begins && f->verifies == verifies && f->aborts == aborts);
    if (expected == OTA_STREAM_OK) {
        assert(staged.partition == &inactive && staged.release == 2 && plans == 2);
        assert(f->consumed == IMAGE_BYTES && f->written == IMAGE_BYTES);
    } else {
        assert(staged.partition == NULL && staged.release == 0);
    }
}

static fixture_t *flash;
static uint8_t flash_bytes[IMAGE_BYTES];
static size_t on_flash_image_length;
static bool reject_metadata, reject_signature, corrupt_readback, revoke_during_readback;
static unsigned boot_selections;

int esp_ota_begin(const esp_partition_t *partition, size_t size, esp_ota_handle_t *handle)
{
    assert(partition == &inactive && size == OTA_WITH_SEQUENTIAL_WRITES);
    assert(!flash->open && flash->begins == 0);
    ++flash->begins;
    flash->open = true;
    *handle = 42;
    return ESP_OK;
}

int esp_ota_write(esp_ota_handle_t handle, const void *data, size_t size)
{
    assert(handle == 42);
    const size_t offset = flash->written;
    assert(flash->open && size == OTA_RELEASE_SECTOR_BYTES && offset < IMAGE_BYTES);
    if (offset == flash->fail_write_at) return -1;
    flash->written += size;
    memcpy(flash_bytes + offset, data, size);
    return ESP_OK;
}

int esp_ota_abort(esp_ota_handle_t handle)
{
    assert(handle == 42);
    abort_upload(flash);
    return ESP_OK;
}

int esp_ota_end(esp_ota_handle_t handle)
{
    assert(handle == 42);
    return verify(flash) ? ESP_OK : -1;
}

int esp_image_get_metadata(const esp_partition_pos_t *body, esp_image_metadata_t *metadata)
{
    assert(flash->open && flash->written == IMAGE_BYTES);
    assert(body->offset == inactive.address && body->size == IMAGE_BYTES);
    metadata->image_len = on_flash_image_length;
    return reject_metadata ? -1 : ESP_OK;
}

int esp_partition_read(const esp_partition_t *partition, size_t offset, void *data, size_t size)
{
    assert(partition == &inactive && offset <= IMAGE_BYTES && size <= IMAGE_BYTES - offset);
    assert(size <= 1024);
    memcpy(data, flash_bytes + offset, size);
    if (corrupt_readback && offset == 0) ((uint8_t *)data)[0] ^= 1;
    if (revoke_during_readback && offset >= 1024) flash->denied = true;
    return ESP_OK;
}

const esp_partition_t *esp_ota_get_running_partition(void) { return &other; }
const esp_partition_t *esp_ota_get_next_update_partition(const esp_partition_t *running)
{
    assert(running == &other);
    return &inactive;
}

int esp_ota_set_boot_partition(const esp_partition_t *partition)
{
    assert(partition == &inactive && !flash->denied);
    ++boot_selections;
    return ESP_OK;
}

/* A deterministic digest stand-in exercises byte binding, not cryptography. */
void mbedtls_sha256_init(mbedtls_sha256_context *sha) { memset(sha, 0, sizeof(*sha)); }
int mbedtls_sha256_starts(mbedtls_sha256_context *sha, int sha224) { assert(sha224 == 0); return 0; }
int mbedtls_sha256_update(mbedtls_sha256_context *sha, const uint8_t *data, size_t size)
{
    for (size_t i = 0; i < size; ++i) {
        const size_t j = sha->offset++ % sizeof(sha->bytes);
        sha->bytes[j] = (sha->bytes[j] * 33U) ^ data[i];
    }
    return 0;
}
int mbedtls_sha256_finish(mbedtls_sha256_context *sha, uint8_t *digest)
{
    assert(sha->offset == IMAGE_BYTES || sha->offset == IMAGE_BYTES - OTA_RELEASE_SECTOR_BYTES);
    memcpy(digest, sha->bytes, sizeof(sha->bytes));
    return 0;
}
void mbedtls_sha256_free(mbedtls_sha256_context *sha) { (void)sha; }

int esp_secure_boot_verify_sbv2_signature_block(const ets_secure_boot_signature_t *block,
    const uint8_t *digest, uint8_t *verified)
{
    assert(block->block[0] == 0xe7 && digest != NULL && verified == NULL);
    return reject_signature ? -1 : ESP_OK;
}

static ota_slot_image_t check_slot(fixture_t *f, ota_stream_result_t expected)
{
    flash = f;
    plans = 0;
    ota_slot_image_t staged = {0};
    assert(ota_slot_stage(IMAGE_BYTES, f, authorized, read_fragment, &staged) == expected);
    assert(!f->open && f->begins == 0 && f->verifies == 0 && f->aborts == 0 && boot_selections == 0);
    if (expected == OTA_STREAM_OK) {
        assert(staged.address == inactive.address && staged.release == 2 && staged.size == IMAGE_BYTES);
        assert(staged.bytes != NULL && memcmp(staged.bytes, image, IMAGE_BYTES) == 0);
    } else assert(staged.bytes == NULL && staged.size == 0);
    return staged;
}

static void check_activation(const ota_slot_image_t *staged, fixture_t *f, int expected, unsigned begins)
{
    flash = f;
    plans = 0;
    assert(ota_slot_activate(staged, f, authorized) == expected);
    assert(!f->open && f->begins == begins);
    assert(boot_selections == (expected == ESP_OK ? 1 : 0));
}

int main(void)
{
    image[0] = 0xe9;
    uint8_t *trailer = image + IMAGE_BYTES - OTA_RELEASE_SECTOR_BYTES;
    memset(trailer, 0xff, OTA_RELEASE_SECTOR_BYTES);
    trailer[0] = 0xe7;
    trailer[1] = 0x02;

    fixture_t f = fresh();
    check(&f, IMAGE_BYTES, OTA_STREAM_OK, 1, 1, 0);
    f = fresh();
    check(&f, IMAGE_BYTES + 1, OTA_STREAM_INVALID_INPUT, 0, 0, 0);
    assert(f.consumed == 0);
    f = fresh();
    f.denied = true;
    check(&f, IMAGE_BYTES, OTA_STREAM_UNAUTHORIZED, 0, 0, 0);
    assert(f.consumed == 0);
    f = fresh();
    f.oversize_read = true;
    check(&f, IMAGE_BYTES, OTA_STREAM_READ, 0, 0, 0);
    f = fresh();
    image[0] = 0;
    check(&f, IMAGE_BYTES, OTA_STREAM_PREFLIGHT, 0, 0, 0);
    image[0] = 0xe9;
    f = fresh();
    f.fail_begin = true;
    check(&f, IMAGE_BYTES, OTA_STREAM_BEGIN, 1, 0, 0);
    f = fresh();
    f.read_limit = OTA_RELEASE_SECTOR_BYTES + 200;
    check(&f, IMAGE_BYTES, OTA_STREAM_READ, 1, 0, 1);
    assert(f.written == OTA_RELEASE_SECTOR_BYTES);
    f = fresh();
    f.revoke_at = OTA_RELEASE_SECTOR_BYTES + 200;
    check(&f, IMAGE_BYTES, OTA_STREAM_UNAUTHORIZED, 1, 0, 1);
    assert(f.written == OTA_RELEASE_SECTOR_BYTES);
    f = fresh();
    f.fail_write_at = OTA_RELEASE_SECTOR_BYTES;
    check(&f, IMAGE_BYTES, OTA_STREAM_WRITE, 1, 0, 1);
    f = fresh();
    trailer[OTA_RELEASE_SECTOR_BYTES - 1] = 0;
    check(&f, IMAGE_BYTES, OTA_STREAM_TRAILER, 1, 0, 1);
    assert(f.written == 2 * OTA_RELEASE_SECTOR_BYTES);
    trailer[OTA_RELEASE_SECTOR_BYTES - 1] = 0xff;
    f = fresh();
    f.fail_verify = true;
    check(&f, IMAGE_BYTES, OTA_STREAM_VERIFY, 1, 1, 0);
    f = fresh();
    f.revoke_on_verify = true;
    check(&f, IMAGE_BYTES, OTA_STREAM_UNAUTHORIZED, 1, 1, 0);
    f = fresh();
    change_slot = true;
    check(&f, IMAGE_BYTES, OTA_STREAM_SLOT_CHANGED, 1, 1, 0);
    change_slot = false;

    f = fresh();
    f.read_limit = OTA_RELEASE_SECTOR_BYTES + 200;
    check_slot(&f, OTA_STREAM_READ);
    f = fresh();
    f.revoke_at = OTA_RELEASE_SECTOR_BYTES + 200;
    check_slot(&f, OTA_STREAM_UNAUTHORIZED);
    f = fresh();
    reject_signature = true;
    check_slot(&f, OTA_STREAM_VERIFY);
    reject_signature = false;
    f = fresh();
    trailer[OTA_RELEASE_SECTOR_BYTES - 1] = 0;
    check_slot(&f, OTA_STREAM_TRAILER);
    trailer[OTA_RELEASE_SECTOR_BYTES - 1] = 0xff;
    f = fresh();
    ota_slot_image_t staged = check_slot(&f, OTA_STREAM_OK);
    ota_slot_discard(&staged);
    assert(!staged.bytes && !staged.size);
    check_activation(&staged, &f, ESP_ERR_INVALID_ARG, 0);

    f = fresh();
    staged = check_slot(&f, OTA_STREAM_OK);
    f.denied = true;
    check_activation(&staged, &f, ESP_ERR_INVALID_STATE, 0);
    f = fresh();
    staged.bytes[IMAGE_BYTES - 1] ^= 1;
    check_activation(&staged, &f, ESP_ERR_OTA_VALIDATE_FAILED, 0);
    staged.bytes[IMAGE_BYTES - 1] ^= 1;
    f = fresh();
    f.fail_write_at = OTA_RELEASE_SECTOR_BYTES;
    check_activation(&staged, &f, ESP_ERR_OTA_VALIDATE_FAILED, 1);
    f = fresh();
    on_flash_image_length = OTA_RELEASE_SECTOR_BYTES;
    check_activation(&staged, &f, ESP_ERR_OTA_VALIDATE_FAILED, 1);
    assert(f.aborts == 1 && f.verifies == 0);
    f = fresh();
    on_flash_image_length = 2 * OTA_RELEASE_SECTOR_BYTES - 19;
    f.fail_verify = true;
    check_activation(&staged, &f, ESP_ERR_OTA_VALIDATE_FAILED, 1);
    f = fresh();
    corrupt_readback = true;
    check_activation(&staged, &f, ESP_ERR_OTA_VALIDATE_FAILED, 1);
    corrupt_readback = false;
    f = fresh();
    revoke_during_readback = true;
    check_activation(&staged, &f, ESP_ERR_INVALID_STATE, 1);
    revoke_during_readback = false;
    f = fresh();
    check_activation(&staged, &f, ESP_OK, 1);
    ota_slot_discard(&staged);
    puts("OTA stream, RAM-only staging and verified inactive-slot activation host cases passed");
    return 0;
}
