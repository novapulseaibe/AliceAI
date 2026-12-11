#include "hal/audio_rec.h"
#include <Arduino.h>
#include <cerrno>
#include <cstdio>
#include <dirent.h>
#include <esp_heap_caps.h>
#include <esp_random.h>
#include <freertos/FreeRTOS.h>
#include <freertos/stream_buffer.h>
#include <freertos/task.h>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>
extern "C" {
#include "third_party/codec_board/codec_board.h"
#include "third_party/codec_board/codec_init.h"
#include "third_party/esp_codec_dev/include/esp_codec_dev.h"
}
#include "core/chime.h"
#include "core/ids.h"
#include "core/pcm.h"
#include "core/wav.h"
#include "hal/fsutil.h"
#include "hal/i2c_bus.h"
#include "hal/notes_store.h"
#include "hal/pins.h"
#include "hal/sdcard.h"

static const uint32_t kBytesPerSec = 16000 * 2;             // mono 16-bit
static const uint32_t kMaxBytes = kBytesPerSec * 600;      // 10 minutes
static const float kMicGainDb = 30.0f;                      // starting point, tune on the real microphone
static const int kSpeakerVolume = 85;                       // 0..100, tune on the real speaker
static const size_t kRingBytes = 128 * 1024;                // 4 s of audio
static const int kFrames = 512;

static esp_codec_dev_handle_t record = nullptr;
static esp_codec_dev_handle_t playback = nullptr;
static StreamBufferHandle_t ring = nullptr;
static StaticStreamBuffer_t ringCtl;
static volatile bool capturing = false;
static volatile uint32_t overruns = 0;

static FILE* wav = nullptr;
static NoteMeta cur;
static uint32_t bytesWritten = 0;
static uint32_t lastSyncMs = 0;
static char errBuf[40] = "";

static bool fail(const char* what, int code = 0) {
    if (code) snprintf(errBuf, sizeof errBuf, "%s %d", what, code);
    else snprintf(errBuf, sizeof errBuf, "%s", what);
    return false;
}
const char* recLastError() { return errBuf; }

static void captureTask(void*) {
    static int16_t stereo[kFrames * 2];
    static int16_t mono[kFrames];
    for (;;) {
        if (!capturing) { vTaskDelay(pdMS_TO_TICKS(10)); continue; }
        if (esp_codec_dev_read(record, stereo, sizeof stereo) == ESP_CODEC_DEV_OK) {
            stereoToMono16(stereo, mono, kFrames);
            if (xStreamBufferSend(ring, mono, sizeof mono, 0) < sizeof mono) overruns = overruns + 1;
        } else {
            vTaskDelay(pdMS_TO_TICKS(5));
        }
    }
}

static bool initOnce() {
    static bool done = false, ok = false;
    if (done) return ok;
    done = true;
    pinMode(PIN_AUDIO_PWR, OUTPUT);
    digitalWrite(PIN_AUDIO_PWR, LOW);  // active low: codec rail on
    delay(20);
    if (!i2cBus()) return fail("bus I2C");
    codec_init_cfg_t cfg = {};
    cfg.in_mode = CODEC_I2S_MODE_STD;
    cfg.out_mode = CODEC_I2S_MODE_STD;
    cfg.in_use_tdm = false;
    cfg.reuse_dev = false;
    int rc = init_codec(&cfg);
    if (rc != 0) return fail("init_codec", rc);
    record = get_record_handle();
    if (!record) return fail("micro absent");
    esp_codec_dev_set_in_gain(record, kMicGainDb);
    playback = get_playback_handle();

    uint8_t* mem = (uint8_t*)heap_caps_malloc(kRingBytes + 1, MALLOC_CAP_SPIRAM);
    if (!mem) return fail("PSRAM tampon");
    ring = xStreamBufferCreateStatic(kRingBytes, 1, mem, &ringCtl);
    xTaskCreatePinnedToCore(captureTask, "capture", 4096, nullptr, 5, nullptr, 1);
    ok = true;
    return ok;
}

static void closeWavQuietly() {
    if (wav) { fclose(wav); wav = nullptr; }
}

bool recActive() { return capturing; }

bool recStart(time_t now, std::string& idOut) {
    if (capturing) return fail("deja en cours");
    errBuf[0] = 0;
    if (!sdMount()) return fail("SD montage");
    if (!initOnce()) return false;  // initOnce() already recorded why
    NoteMeta m;
    m.id = makeNoteId(now, esp_random());
    m.recordedAt = now;
    m.status = Status::Pending;

    std::string path = noteFile(m.id, "wav");
    if (!fsMkdirs(dirOf(path))) {
        // the card may have been pulled out and put back: remount once before giving up
        if (!sdRemount()) return fail("carte SD absente");
        if (!fsMkdirs(dirOf(path))) return fail("dossier SD", errno);
    }
    wav = fopen(path.c_str(), "wb");
    if (!wav) return fail("ouvre wav", errno);
    uint8_t hdr[44];
    wavHeader(hdr, 0);  // data size 0 marks "unfinished": recRepairOrphans() fixes it after a power cut
    if (fwrite(hdr, 1, 44, wav) != 44 || fflush(wav) != 0) {
        closeWavQuietly();
        unlink(path.c_str());
        return fail("ecrit wav", errno);
    }
    if (!noteWriteMeta(m)) {
        closeWavQuietly();
        unlink(path.c_str());
        return fail("ecrit json", errno);
    }
    fsync(fileno(wav));

    esp_codec_dev_sample_info_t fs = {};
    fs.sample_rate = 16000;
    fs.channel = 2;  // the ES8311 I2S link is stereo; capture task keeps the left channel
    fs.bits_per_sample = 16;
    int orc = esp_codec_dev_open(record, &fs);
    if (orc != ESP_CODEC_DEV_OK) {
        closeWavQuietly();
        unlink(path.c_str());
        return fail("codec open", orc);
    }
    xStreamBufferReset(ring);
    cur = m;
    bytesWritten = 0;
    overruns = 0;
    lastSyncMs = millis();
    idOut = m.id;
    capturing = true;
    return true;
}

static bool drain() {
    static uint8_t buf[4096];
    size_t n;
    while ((n = xStreamBufferReceive(ring, buf, sizeof buf, 0)) > 0) {
        if (fwrite(buf, 1, n, wav) != n) return false;
        bytesWritten += n;
    }
    return true;
}

Event recPump() {
    if (!capturing || !wav) return Event::None;
    if (!drain()) return Event::SdError;
    if (millis() - lastSyncMs > 1000) {   // a power cut loses at most ~1 s
        fflush(wav);
        fsync(fileno(wav));
        lastSyncMs = millis();
    }
    return bytesWritten >= kMaxBytes ? Event::RecordMaxReached : Event::None;
}

bool recStop(NoteMeta& out) {
    if (!capturing) return false;
    capturing = false;
    vTaskDelay(pdMS_TO_TICKS(60));  // let the capture task finish its current read
    esp_codec_dev_close(record);
    bool ok = drain();
    uint8_t hdr[44];
    wavHeader(hdr, bytesWritten);
    ok = ok && fseek(wav, 0, SEEK_SET) == 0 && fwrite(hdr, 1, 44, wav) == 44;
    fflush(wav);
    fsync(fileno(wav));
    closeWavQuietly();
    cur.durationMs = (uint32_t)((uint64_t)bytesWritten * 1000 / kBytesPerSec);
    ok = noteWriteMeta(cur) && ok;
    out = cur;
    return ok;
}

// 16 kHz, 16-bit, both channels: the format of everything we play.
static bool openSpeaker() {
    if (!initOnce()) return false;
    if (!playback) return fail("haut-parleur absent");
    esp_codec_dev_sample_info_t fs = {};
    fs.sample_rate = 16000;
    fs.channel = 2;
    fs.bits_per_sample = 16;
    int rc = esp_codec_dev_open(playback, &fs);
    if (rc != ESP_CODEC_DEV_OK) return fail("codec open", rc);
    esp_codec_dev_set_out_vol(playback, kSpeakerVolume);
    return true;
}

static bool speak(const int16_t* mono, size_t n) {   // n <= kFrames
    static int16_t stereo[kFrames * 2];
    for (size_t i = 0; i < n; i++) stereo[2 * i] = stereo[2 * i + 1] = mono[i];
    return esp_codec_dev_write(playback, stereo, n * 2 * sizeof mono[0]) == ESP_CODEC_DEV_OK;
}

bool recChime() {
    if (capturing || !openSpeaker()) return false;
    static int16_t mono[kFrames];
    bool ok = true;
    // a few blocks of silence past the end, so closing the codec does not cut the tail
    for (size_t at = 0; ok && at < kChimeSamples + 4 * kFrames; at += kFrames) {
        for (size_t i = 0; i < kFrames; i++) mono[i] = chimeSample(at + i);
        ok = speak(mono, kFrames);
    }
    esp_codec_dev_close(playback);
    return ok;
}

bool recPlay(const std::string& id, bool (*stop)()) {
    if (capturing) return fail("micro en cours");
    errBuf[0] = 0;
    if (!sdMount()) return fail("SD montage");
    FILE* f = fopen(noteFile(id, "wav").c_str(), "rb");
    if (!f) return fail("audio introuvable");
    if (fseek(f, 44, SEEK_SET) != 0 || !openSpeaker()) { fclose(f); return false; }
    static int16_t mono[kFrames];
    size_t n;
    bool ok = true;
    while (ok && !stop() && (n = fread(mono, sizeof mono[0], kFrames, f)) > 0) ok = speak(mono, n);
    esp_codec_dev_close(playback);
    fclose(f);
    return ok ? true : fail("lecture");
}

// ---- crash recovery -------------------------------------------------------------------------

static int repairDir(const std::string& dir, int depth) {
    int fixed = 0;
    DIR* d = opendir(dir.c_str());
    if (!d) return 0;
    std::vector<std::string> subdirs, wavs;
    struct dirent* e;
    while ((e = readdir(d)) != nullptr) {
        std::string name = e->d_name;
        if (name == "." || name == "..") continue;
        if (e->d_type == DT_DIR) { if (depth < 3) subdirs.push_back(dir + "/" + name); }
        else if (name.size() > 4 && name.compare(name.size() - 4, 4, ".wav") == 0) wavs.push_back(dir + "/" + name);
    }
    closedir(d);
    for (const auto& s : subdirs) fixed += repairDir(s, depth + 1);
    for (const auto& path : wavs) {
        struct stat st;
        if (stat(path.c_str(), &st) != 0) continue;
        FILE* f = fopen(path.c_str(), "r+b");
        if (!f) continue;
        uint8_t hdr[44];
        bool need = fread(hdr, 1, 44, f) == 44 && wavNeedsRepair(hdr, (uint32_t)st.st_size);
        if (need) {
            uint32_t bytes = wavDataBytesFromFileSize((uint32_t)st.st_size);
            wavHeader(hdr, bytes);
            if (fseek(f, 0, SEEK_SET) == 0 && fwrite(hdr, 1, 44, f) == 44) {
                fflush(f);
                fsync(fileno(f));
                fixed++;
                // make sure a metadata file exists so the recording is synced, and fix its duration
                std::string id = path.substr(path.find_last_of('/') + 1);
                id = id.substr(0, id.size() - 4);
                if (isValidNoteId(id)) {
                    std::string text;
                    NoteMeta m;
                    if (!(fsReadAll(noteFile(id, "json"), text, 8 * 1024) && metaFromJson(text, m))) {
                        m = NoteMeta();
                        m.id = id;
                    }
                    m.durationMs = (uint32_t)((uint64_t)bytes * 1000 / kBytesPerSec);
                    noteWriteMeta(m);
                }
            }
        }
        fclose(f);
    }
    return fixed;
}

int recRepairOrphans() {
    if (!sdMount()) return 0;
    return repairDir("/sdcard/notes", 0);
}
