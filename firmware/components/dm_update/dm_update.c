#include "dm_update.h"

#include <stdarg.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#include "dm_ota.h"
#include "esp_app_desc.h"
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_https_ota.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

static const char *TAG = "update";

static struct {
    SemaphoreHandle_t mu;
    const char *board;
    void (*on_change)(void);
    char url[DM_OTA_URL_MAX];
    char status[96]; // under mu
    atomic_bool running, installed;
    atomic_uint changes;
} u = {.status = "none"};

static void set_status(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

static void set_status(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    xSemaphoreTake(u.mu, portMAX_DELAY);
    vsnprintf(u.status, sizeof(u.status), fmt, ap);
    xSemaphoreGive(u.mu);
    va_end(ap);
    atomic_fetch_add(&u.changes, 1);
    if (u.on_change) {
        u.on_change();
    }
}

void dm_update_init(const char *board, void (*on_change)(void))
{
    u.mu = xSemaphoreCreateMutex();
    u.board = board;
    u.on_change = on_change;
    // An image the bootloader gave up on stays in the other slot until the
    // next update overwrites it.
    const esp_partition_t *bad = esp_ota_get_last_invalid_partition();
    esp_app_desc_t desc;
    if (bad != NULL && esp_ota_get_partition_description(bad, &desc) == ESP_OK) {
        ESP_LOGW(TAG, "the last update (%s) was rolled back", desc.version);
        snprintf(u.status, sizeof(u.status), "rolled back from %s", desc.version);
    }
}

static void fail(esp_https_ota_handle_t h, const char *why, esp_err_t err)
{
    if (h != NULL) {
        esp_https_ota_abort(h);
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "%s (%s)", why, esp_err_to_name(err));
        set_status("failed: %s (%s)", why, esp_err_to_name(err));
    } else {
        ESP_LOGE(TAG, "%s", why);
        set_status("failed: %s", why);
    }
}

static void update_task(void *arg)
{
    (void)arg;
    ESP_LOGI(TAG, "from %s", u.url);
    set_status("downloading");
    const esp_http_client_config_t http = {
        .url = u.url,
        .crt_bundle_attach = esp_crt_bundle_attach,
        .timeout_ms = 15000,
        .keep_alive_enable = true,
        .buffer_size = 4096, // also the pieces written to flash
        // A release asset on GitHub redirects to a signed address of some
        // 700 characters; the request line has to fit in here.
        .buffer_size_tx = 2048,
    };
    const esp_https_ota_config_t cfg = {.http_config = &http};
    esp_https_ota_handle_t h = NULL;
    esp_err_t err = esp_https_ota_begin(&cfg, &h);
    if (err != ESP_OK) {
        fail(NULL, "no image at that address", err);
        goto out;
    }
    esp_app_desc_t desc;
    err = esp_https_ota_get_img_desc(h, &desc);
    if (err != ESP_OK) {
        fail(h, "not a firmware image", err);
        goto out;
    }
    desc.project_name[sizeof(desc.project_name) - 1] = '\0';
    desc.version[sizeof(desc.version) - 1] = '\0';
    const char *board = dm_ota_board(desc.project_name);
    if (board == NULL || strcmp(board, u.board) != 0) {
        ESP_LOGE(TAG, "image \"%s\" is not for this board (%s)", desc.project_name, u.board);
        esp_https_ota_abort(h);
        set_status("failed: image is for %.24s, this light is %s", board ? board : desc.project_name, u.board);
        goto out;
    }
    const esp_app_desc_t *mine = esp_app_get_description();
    if (memcmp(desc.app_elf_sha256, mine->app_elf_sha256, sizeof(desc.app_elf_sha256)) == 0) {
        ESP_LOGI(TAG, "already running this image (%s)", desc.version);
        esp_https_ota_abort(h);
        set_status("up to date (%s)", desc.version);
        goto out;
    }
    ESP_LOGI(TAG, "%s → %s, %d bytes", mine->version, desc.version, esp_https_ota_get_image_size(h));
    set_status("downloading %s", desc.version);
    int logged = 0;
    while ((err = esp_https_ota_perform(h)) == ESP_ERR_HTTPS_OTA_IN_PROGRESS) {
        int total = esp_https_ota_get_image_size(h);
        int tenth = total > 0 ? (int)((int64_t)esp_https_ota_get_image_len_read(h) * 10 / total) : 0;
        if (tenth > logged) {
            logged = tenth;
            ESP_LOGI(TAG, "%d %%", tenth * 10);
        }
    }
    if (err != ESP_OK) {
        fail(h, "download broke off", err);
        goto out;
    }
    if (!esp_https_ota_is_complete_data_received(h)) {
        fail(h, "download incomplete", ESP_OK);
        goto out;
    }
    // Checks the image's checksum and makes it the one to boot.
    err = esp_https_ota_finish(h);
    if (err != ESP_OK) {
        fail(NULL, err == ESP_ERR_OTA_VALIDATE_FAILED ? "image damaged" : "could not install", err);
        goto out;
    }
    ESP_LOGI(TAG, "%s installed, restarting", desc.version);
    atomic_store(&u.installed, true);
    set_status("installed %s, restarting", desc.version);
out:
    ESP_LOGI(TAG, "stack: %u bytes never used", (unsigned)uxTaskGetStackHighWaterMark(NULL));
    atomic_store(&u.running, false);
    if (u.on_change) {
        u.on_change();
    }
    vTaskDelete(NULL);
}

esp_err_t dm_update_start(const char *url)
{
    if (u.mu == NULL || strlen(url) >= sizeof(u.url)) {
        return ESP_ERR_INVALID_ARG;
    }
    if (atomic_load(&u.installed) || atomic_exchange(&u.running, true)) {
        return ESP_ERR_INVALID_STATE;
    }
    strcpy(u.url, url);
    if (xTaskCreate(update_task, "update", 8192, NULL, 4, NULL) != pdPASS) {
        atomic_store(&u.running, false);
        set_status("failed: out of memory");
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

void dm_update_reject(const char *why)
{
    if (u.mu != NULL && !atomic_load(&u.running) && !atomic_load(&u.installed)) {
        ESP_LOGW(TAG, "%s", why);
        set_status("failed: %s", why);
    }
}

bool dm_update_running(void)
{
    return atomic_load(&u.running);
}

bool dm_update_installed(void)
{
    return atomic_load(&u.installed);
}

void dm_update_status(char *out, size_t cap)
{
    if (u.mu == NULL) {
        snprintf(out, cap, "none");
        return;
    }
    xSemaphoreTake(u.mu, portMAX_DELAY);
    snprintf(out, cap, "%s", u.status);
    xSemaphoreGive(u.mu);
}

uint32_t dm_update_changes(void)
{
    return atomic_load(&u.changes);
}
