#include "audio/AudioManager.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>

#if defined(_WIN32) && !defined(PEGA_TOTO_HEADLESS_AUDIO)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <mmsystem.h>
#elif !defined(_WIN32) && !defined(PEGA_TOTO_HEADLESS_AUDIO)
#include <fcntl.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace paw {

#if defined(_WIN32) && !defined(PEGA_TOTO_HEADLESS_AUDIO)
struct AudioManager::WindowsCoinVoices {
  std::array<HWAVEOUT, kMaxCoinVoices> devices{};
  std::array<WAVEHDR, kMaxCoinVoices> headers{};
};

void AudioManager::closeCoinVoices() {
  if (!coinVoices_) return;
  for (std::size_t i = 0; i < kMaxCoinVoices; ++i) {
    if (!coinVoices_->devices[i]) continue;
    waveOutReset(coinVoices_->devices[i]);
    waveOutUnprepareHeader(coinVoices_->devices[i], &coinVoices_->headers[i], sizeof(WAVEHDR));
    waveOutClose(coinVoices_->devices[i]);
  }
  coinVoices_.reset();
}

void AudioManager::initializeCoinVoices() {
  const std::size_t idx = static_cast<std::size_t>(SoundId::CookieCollect);
  if (scaledWavs_[idx].empty()) return;
  coinVoices_.reset(new WindowsCoinVoices());
  const WavHeaderInfo& info = wavInfos_[idx];
  WAVEFORMATEX format{};
  format.wFormatTag = WAVE_FORMAT_PCM;
  format.nChannels = info.channels;
  format.nSamplesPerSec = info.sampleRate;
  format.wBitsPerSample = info.bitsPerSample;
  format.nBlockAlign = format.nChannels * format.wBitsPerSample / 8;
  format.nAvgBytesPerSec = format.nSamplesPerSec * format.nBlockAlign;
  for (std::size_t i = 0; i < kMaxCoinVoices; ++i) {
    HWAVEOUT& device = coinVoices_->devices[i];
    if (waveOutOpen(&device, WAVE_MAPPER, &format, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) {
      device = nullptr;
      std::fprintf(stderr, "[Audio] Aviso: voz de moeda %u indisponivel.\n", static_cast<unsigned>(i));
      break;
    }
    WAVEHDR& header = coinVoices_->headers[i];
    header.lpData = reinterpret_cast<char*>(scaledWavs_[idx].data() + info.dataOffset);
    header.dwBufferLength = info.dataSize;
    if (waveOutPrepareHeader(device, &header, sizeof(header)) != MMSYSERR_NOERROR) {
      waveOutClose(device);
      device = nullptr;
      break;
    }
  }
}

bool AudioManager::playCoinVoice() {
  if (!coinVoices_) return false;
  for (std::size_t i = 0; i < kMaxCoinVoices; ++i) {
    WAVEHDR& header = coinVoices_->headers[i];
    if (coinVoices_->devices[i] && !(header.dwFlags & WHDR_INQUEUE)) {
      return waveOutWrite(coinVoices_->devices[i], &header, sizeof(header)) == MMSYSERR_NOERROR;
    }
  }
  return false;
}
#endif

int AudioManager::activeCoinVoiceCount() const {
  int count = 0;
#if defined(_WIN32) && !defined(PEGA_TOTO_HEADLESS_AUDIO)
  if (coinVoices_) {
    for (const WAVEHDR& header : coinVoices_->headers) {
      if (header.dwFlags & WHDR_INQUEUE) ++count;
    }
  }
#endif
  return count;
}

namespace {

std::uint16_t readLe16(const std::uint8_t *p) {
  return static_cast<std::uint16_t>(p[0]) |
         (static_cast<std::uint16_t>(p[1]) << 8);
}

std::uint32_t readLe32(const std::uint8_t *p) {
  return static_cast<std::uint32_t>(p[0]) |
         (static_cast<std::uint32_t>(p[1]) << 8) |
         (static_cast<std::uint32_t>(p[2]) << 16) |
         (static_cast<std::uint32_t>(p[3]) << 24);
}

#if !defined(PEGA_TOTO_HEADLESS_AUDIO)
bool parseWavBytes(const std::uint8_t *data, std::size_t size,
                   WavHeaderInfo &info) {
  info = WavHeaderInfo();
  if (data == nullptr || size < 44u) {
    return false;
  }
  if (std::memcmp(data, "RIFF", 4) != 0 ||
      std::memcmp(data + 8, "WAVE", 4) != 0) {
    return false;
  }

  bool foundFmt = false;
  bool foundData = false;
  std::size_t pos = 12u;
  while (pos + 8u <= size) {
    const std::uint32_t chunkSize = readLe32(data + pos + 4u);
    const std::size_t payloadPos = pos + 8u;
    if (payloadPos > size || chunkSize > size - payloadPos) {
      break;
    }
    if (std::memcmp(data + pos, "fmt ", 4) == 0 && chunkSize >= 16u) {
      info.audioFormat = readLe16(data + payloadPos + 0u);
      info.channels = readLe16(data + payloadPos + 2u);
      info.sampleRate = readLe32(data + payloadPos + 4u);
      info.bitsPerSample = readLe16(data + payloadPos + 14u);
      foundFmt = true;
    } else if (std::memcmp(data + pos, "data", 4) == 0) {
      info.dataOffset = static_cast<std::uint32_t>(payloadPos);
      info.dataSize = chunkSize;
      foundData = true;
    }
    const std::size_t paddedSize =
        static_cast<std::size_t>(chunkSize) + (chunkSize & 1u);
    if (payloadPos + paddedSize <= pos) {
      break;
    }
    pos = payloadPos + paddedSize;
  }

  info.valid = foundFmt && foundData && info.audioFormat == 1u &&
               info.channels >= 1u && info.sampleRate > 0u &&
               info.bitsPerSample == 16u && info.dataSize > 0u;
  return info.valid;
}
#endif

float clampUnit(float v) {
  if (v < 0.0f) {
    return 0.0f;
  }
  if (v > 1.0f) {
    return 1.0f;
  }
  return v;
}

bool isFinitePositive(float v) { return (v == v) && (v > 0.0f) && (v < 1e6f); }

#if !defined(_WIN32) && !defined(PEGA_TOTO_HEADLESS_AUDIO)
bool pathExists(const char *p) {
  if (p == nullptr || p[0] == '\0') {
    return false;
  }
  struct stat st;
  return ::stat(p, &st) == 0;
}

std::string findExecutable(const char *name) {
  if (name == nullptr || name[0] == '\0') {
    return std::string();
  }
  const char *fixedDirs[] = {"/usr/bin", "/bin", "/usr/local/bin",
                             "/opt/homebrew/bin"};
  for (std::size_t i = 0; i < sizeof(fixedDirs) / sizeof(fixedDirs[0]); ++i) {
    std::string candidate = std::string(fixedDirs[i]) + "/" + name;
    if (::access(candidate.c_str(), X_OK) == 0) {
      return candidate;
    }
  }
  const char *envPath = std::getenv("PATH");
  if (envPath == nullptr) {
    return std::string();
  }
  std::string pathStr(envPath);
  std::size_t start = 0u;
  while (start <= pathStr.size()) {
    std::size_t colon = pathStr.find(':', start);
    if (colon == std::string::npos) {
      colon = pathStr.size();
    }
    if (colon > start) {
      std::string candidate = pathStr.substr(start, colon - start) + "/" + name;
      if (::access(candidate.c_str(), X_OK) == 0) {
        return candidate;
      }
    }
    start = colon + 1u;
  }
  return std::string();
}

#if !defined(__APPLE__)
bool hasLinuxPipeWireSocket() {
  const char *xdg = std::getenv("XDG_RUNTIME_DIR");
  if (xdg != nullptr && xdg[0] != '\0') {
    std::string sock = std::string(xdg) + "/pipewire-0";
    if (pathExists(sock.c_str())) {
      return true;
    }
  }
  const char *pwRemote = std::getenv("PIPEWIRE_REMOTE");
  return pwRemote != nullptr && pwRemote[0] != '\0';
}

bool hasLinuxPulseSocket() {
  const char *pulseServer = std::getenv("PULSE_SERVER");
  if (pulseServer != nullptr && pulseServer[0] != '\0') {
    return true;
  }
  const char *xdg = std::getenv("XDG_RUNTIME_DIR");
  if (xdg != nullptr && xdg[0] != '\0') {
    std::string sock = std::string(xdg) + "/pulse/native";
    if (pathExists(sock.c_str())) {
      return true;
    }
  }
  return false;
}

bool hasLinuxAlsaDevice() {
  return pathExists("/dev/snd/timer") || pathExists("/dev/snd") ||
         pathExists("/proc/asound/cards");
}
#endif
#endif

} // namespace

AudioManager::AudioManager()
    : initialized_(false), backend_(AudioBackend::Null), muted_(false),
      volume_(kDefaultVolume), elapsedTime_(0.0f), loadedAssetCount_(0),
      playedCount_(0), suppressedByCooldownCount_(0), suppressedByMuteCount_(0),
      assetAvailable_(), assetPaths_(), lastPlayTime_(), wavInfos_()
#if defined(_WIN32) && !defined(PEGA_TOTO_HEADLESS_AUDIO)
      ,
      rawWavs_(), scaledWavs_()
#elif !defined(PEGA_TOTO_HEADLESS_AUDIO)
      ,
      playerExecutable_(), activePids_()
#endif
{
  assetAvailable_.fill(false);
  lastPlayTime_.fill(-100.0f);
#if !defined(_WIN32) && !defined(PEGA_TOTO_HEADLESS_AUDIO)
  activePids_.fill(-1);
#endif
}

AudioManager::~AudioManager() { shutdown(); }

float AudioManager::cooldownSeconds(SoundId id) {
  switch (id) {
  case SoundId::UiNavigate:
    return 0.045f;
  case SoundId::UiConfirm:
    return 0.050f;
  case SoundId::UiBack:
    return 0.050f;
  case SoundId::RunStart:
    return 0.120f;
  case SoundId::LaneSwitch:
    return 0.060f;
  case SoundId::Jump:
    return 0.050f;
  case SoundId::SuperJump:
    return 0.060f;
  case SoundId::Trampoline:
    return 0.120f;
  case SoundId::DuckSlide:
    return 0.070f;
  case SoundId::CookieCollect:
  case SoundId::PowerUpCollect:
  case SoundId::ShieldCollect:
    return 0.0f;
  case SoundId::MischiefActivate:
    return 0.120f;
  case SoundId::ObstacleHit:
    return 0.150f;
  case SoundId::ShieldBreak:
    return 0.150f;
  case SoundId::ObstacleDestroy:
    return 0.090f;
  case SoundId::DogBark:
    return 0.150f;
  case SoundId::AchievementUnlock:
    return 0.250f;
  case SoundId::Victory:
    return 0.200f;
  case SoundId::GameOver:
    return 0.200f;
  default:
    return 0.050f;
  }
}

bool AudioManager::inspectWavFile(const char *path, WavHeaderInfo *outInfo) {
  if (path == nullptr || path[0] == '\0') {
    return false;
  }
  std::ifstream in(path, std::ios::binary | std::ios::ate);
  if (!in.is_open()) {
    return false;
  }
  const std::streamoff endPos = in.tellg();
  if (endPos < 44) {
    return false;
  }
  const std::size_t readSize =
      static_cast<std::size_t>(std::min<std::streamoff>(endPos, 4096));
  in.seekg(0, std::ios::beg);
  std::vector<std::uint8_t> head(readSize, 0u);
  if (!in.read(reinterpret_cast<char *>(&head[0]),
               static_cast<std::streamsize>(readSize))) {
    return false;
  }
  // Verify RIFF/WAVE and fmt + data headers cleanly without needing full
  // payload read
  if (readSize < 44u || std::memcmp(&head[0], "RIFF", 4) != 0 ||
      std::memcmp(&head[8], "WAVE", 4) != 0) {
    return false;
  }
  WavHeaderInfo info;
  bool foundFmt = false;
  bool foundData = false;
  std::size_t pos = 12u;
  while (pos + 8u <= readSize) {
    const std::uint32_t chunkSize = readLe32(&head[pos + 4u]);
    const std::size_t payloadPos = pos + 8u;
    if (std::memcmp(&head[pos], "fmt ", 4) == 0 && chunkSize >= 16u &&
        payloadPos + 16u <= readSize) {
      info.audioFormat = readLe16(&head[payloadPos + 0u]);
      info.channels = readLe16(&head[payloadPos + 2u]);
      info.sampleRate = readLe32(&head[payloadPos + 4u]);
      info.bitsPerSample = readLe16(&head[payloadPos + 14u]);
      foundFmt = true;
    } else if (std::memcmp(&head[pos], "data", 4) == 0) {
      info.dataOffset = static_cast<std::uint32_t>(payloadPos);
      info.dataSize = chunkSize;
      foundData = true;
      break;
    }
    const std::size_t paddedSize =
        static_cast<std::size_t>(chunkSize) + (chunkSize & 1u);
    if (payloadPos + paddedSize <= pos) {
      break;
    }
    pos = payloadPos + paddedSize;
  }
  const std::uint64_t fileBytes = static_cast<std::uint64_t>(endPos);
  info.valid = foundFmt && foundData && info.audioFormat == 1u &&
               info.channels >= 1u && info.sampleRate > 0u &&
               info.bitsPerSample == 16u && info.dataSize > 0u &&
               static_cast<std::uint64_t>(info.dataOffset) +
                       static_cast<std::uint64_t>(info.dataSize) <=
                   fileBytes;
  if (outInfo != nullptr) {
    *outInfo = info;
  }
  return info.valid;
}

bool AudioManager::init(bool headlessMode) {
  shutdown();

  initialized_ = true;
  backend_ = AudioBackend::Null;
  elapsedTime_ = 0.0f;
  loadedAssetCount_ = 0;
  playedCount_ = 0;
  suppressedByCooldownCount_ = 0;
  suppressedByMuteCount_ = 0;
  assetAvailable_.fill(false);
  lastPlayTime_.fill(-100.0f);

  for (std::size_t i = 0; i < kSoundCount; ++i) {
    const SoundId id = static_cast<SoundId>(i);
    const char *relPath = defaultSoundAssetPath(id);
    assetPaths_[i] = (relPath != nullptr) ? relPath : "";
    WavHeaderInfo info;
    if (inspectWavFile(assetPaths_[i].c_str(), &info)) {
      assetAvailable_[i] = true;
      wavInfos_[i] = info;
      ++loadedAssetCount_;
    } else {
      std::fprintf(stderr,
                   "[Audio] Aviso: asset WAV ausente ou invalido '%s' (%s); "
                   "SFX ignorado.\n",
                   assetPaths_[i].c_str(), soundIdName(id));
    }
  }

  const char *envNoAudio = std::getenv("PEGA_TOTO_NO_AUDIO");
  const bool envDisabled = (envNoAudio != nullptr && envNoAudio[0] != '\0' &&
                            std::strcmp(envNoAudio, "0") != 0);
  if (headlessMode || envDisabled) {
    backend_ = AudioBackend::Null;
    return true;
  }

#if defined(PEGA_TOTO_HEADLESS_AUDIO)
  backend_ = AudioBackend::Null;
#elif defined(_WIN32)
  for (std::size_t i = 0; i < kSoundCount; ++i) {
    if (!assetAvailable_[i]) {
      continue;
    }
    std::ifstream in(assetPaths_[i].c_str(), std::ios::binary | std::ios::ate);
    if (!in.is_open()) {
      assetAvailable_[i] = false;
      continue;
    }
    const std::streamoff sz = in.tellg();
    if (sz <= 0) {
      assetAvailable_[i] = false;
      continue;
    }
    in.seekg(0, std::ios::beg);
    rawWavs_[i].resize(static_cast<std::size_t>(sz));
    if (!in.read(reinterpret_cast<char *>(&rawWavs_[i][0]), sz)) {
      rawWavs_[i].clear();
      assetAvailable_[i] = false;
      continue;
    }
    WavHeaderInfo parsed;
    if (!parseWavBytes(&rawWavs_[i][0], rawWavs_[i].size(), parsed)) {
      rawWavs_[i].clear();
      assetAvailable_[i] = false;
      continue;
    }
    wavInfos_[i] = parsed;
  }
  rebuildScaledWindowsBuffers();
  backend_ = AudioBackend::WinMM;
#elif defined(__APPLE__)
  playerExecutable_ = findExecutable("afplay");
  if (!playerExecutable_.empty()) {
    backend_ = AudioBackend::AfPlay;
  }
#else
  if (hasLinuxPipeWireSocket()) {
    playerExecutable_ = findExecutable("pw-play");
    if (!playerExecutable_.empty()) {
      backend_ = AudioBackend::PipeWire;
    }
  }
  if (backend_ == AudioBackend::Null && hasLinuxPulseSocket()) {
    playerExecutable_ = findExecutable("paplay");
    if (!playerExecutable_.empty()) {
      backend_ = AudioBackend::PulseAudio;
    }
  }
  if (backend_ == AudioBackend::Null && hasLinuxAlsaDevice()) {
    playerExecutable_ = findExecutable("aplay");
    if (!playerExecutable_.empty()) {
      backend_ = AudioBackend::Alsa;
    }
  }
#endif

  return true;
}

void AudioManager::shutdown() {
  reapFinishedVoices(true);
#if defined(_WIN32) && !defined(PEGA_TOTO_HEADLESS_AUDIO)
  if (backend_ == AudioBackend::WinMM) {
    ::PlaySoundA(nullptr, nullptr, 0);
  }
  closeCoinVoices();
  for (std::size_t i = 0; i < kSoundCount; ++i) {
    rawWavs_[i].clear();
    scaledWavs_[i].clear();
  }
#elif !defined(PEGA_TOTO_HEADLESS_AUDIO)
  playerExecutable_.clear();
#endif
  backend_ = AudioBackend::Null;
  initialized_ = false;
}

void AudioManager::update(float dt) {
  if (isFinitePositive(dt)) {
    elapsedTime_ += dt;
  }
  reapFinishedVoices(false);
}

void AudioManager::reapFinishedVoices(bool waitForAll) {
#if !defined(_WIN32) && !defined(PEGA_TOTO_HEADLESS_AUDIO)
  for (std::size_t i = 0; i < kMaxVoices; ++i) {
    const pid_t pid = static_cast<pid_t>(activePids_[i]);
    if (pid <= 0) {
      continue;
    }
    if (waitForAll) {
      ::kill(pid, SIGTERM);
      ::waitpid(pid, nullptr, 0);
      activePids_[i] = -1;
    } else {
      const pid_t res = ::waitpid(pid, nullptr, WNOHANG);
      if (res == pid || res < 0) {
        activePids_[i] = -1;
      }
    }
  }
#else
  (void)waitForAll;
#endif
}

bool AudioManager::play(SoundId id) {
  if (!initialized_) {
    return false;
  }
  const int idxInt = static_cast<int>(id);
  if (idxInt < 0 || idxInt >= static_cast<int>(SoundId::Count)) {
    return false;
  }
  const std::size_t idx = static_cast<std::size_t>(idxInt);
  if (!assetAvailable_[idx]) {
    return false;
  }
  if (muted_ || volume_ <= 0.001f) {
    ++suppressedByMuteCount_;
    return false;
  }

  const float cd = cooldownSeconds(id);
  if ((elapsedTime_ - lastPlayTime_[idx]) < cd) {
    ++suppressedByCooldownCount_;
    return false;
  }

  lastPlayTime_[idx] = elapsedTime_;
  ++playedCount_;

  if (backend_ == AudioBackend::Null) {
    return true;
  }
  return dispatchBackend(idx);
}

bool AudioManager::dispatchBackend(std::size_t idx) {
#if defined(PEGA_TOTO_HEADLESS_AUDIO)
  (void)idx;
  return true;
#elif defined(_WIN32)
  if (idx == static_cast<std::size_t>(SoundId::CookieCollect)) {
    return playCoinVoice();
  }
  if (backend_ != AudioBackend::WinMM || scaledWavs_[idx].empty()) {
    return false;
  }
  return ::PlaySoundA(reinterpret_cast<const char *>(&scaledWavs_[idx][0]),
                      nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT) != FALSE;
#else
  if (playerExecutable_.empty()) {
    return false;
  }
  reapFinishedVoices(false);
  std::size_t freeSlot = kMaxVoices;
  for (std::size_t i = 0; i < kMaxVoices; ++i) {
    if (activePids_[i] <= 0) {
      freeSlot = i;
      break;
    }
  }
  if (freeSlot >= kMaxVoices) {
    return false;
  }

  char volArg[32];
  if (backend_ == AudioBackend::PipeWire || backend_ == AudioBackend::AfPlay) {
    std::snprintf(volArg, sizeof(volArg), "%.2f",
                  static_cast<double>(clampUnit(volume_)));
  } else if (backend_ == AudioBackend::PulseAudio) {
    const int paVol =
        static_cast<int>(std::floor(clampUnit(volume_) * 65536.0f + 0.5f));
    std::snprintf(volArg, sizeof(volArg), "--volume=%d", paVol);
  } else {
    volArg[0] = '\0';
  }

  const char *exe = playerExecutable_.c_str();
  const char *wavPath = assetPaths_[idx].c_str();

  const pid_t pid = ::fork();
  if (pid < 0) {
    return false;
  }
  if (pid == 0) {
    const int devNull = ::open("/dev/null", O_RDWR);
    if (devNull >= 0) {
      ::dup2(devNull, STDIN_FILENO);
      ::dup2(devNull, STDOUT_FILENO);
      ::dup2(devNull, STDERR_FILENO);
      if (devNull > STDERR_FILENO) {
        ::close(devNull);
      }
    }
    if (backend_ == AudioBackend::PipeWire) {
      char *const argv[] = {const_cast<char *>(exe),
                            const_cast<char *>("--volume"), volArg,
                            const_cast<char *>(wavPath), nullptr};
      ::execvp(exe, argv);
    } else if (backend_ == AudioBackend::AfPlay) {
      char *const argv[] = {const_cast<char *>(exe), const_cast<char *>("-v"),
                            volArg, const_cast<char *>(wavPath), nullptr};
      ::execvp(exe, argv);
    } else if (backend_ == AudioBackend::PulseAudio) {
      char *const argv[] = {const_cast<char *>(exe), volArg,
                            const_cast<char *>(wavPath), nullptr};
      ::execvp(exe, argv);
    } else {
      // ALSA (aplay): aplica ganho em memoria via pipe sem alterar o .wav em
      // disco
      if (volume_ < 0.999f) {
        std::ifstream in(wavPath, std::ios::binary | std::ios::ate);
        if (in.is_open()) {
          const std::streamoff sz = in.tellg();
          if (sz >= 44) {
            std::vector<std::uint8_t> rawBuf(static_cast<std::size_t>(sz));
            in.seekg(0, std::ios::beg);
            if (in.read(reinterpret_cast<char *>(&rawBuf[0]), sz)) {
              WavHeaderInfo info;
              std::vector<std::uint8_t> scaledBuf;
              if (parseWavBytes(&rawBuf[0], rawBuf.size(), info) &&
                  scaleWavPcm16Buffer(rawBuf, info, volume_, scaledBuf)) {
                int pipeFd[2] = {-1, -1};
                if (::pipe(pipeFd) == 0) {
                  const pid_t mid = ::fork();
                  if (mid == 0) {
                    ::close(pipeFd[0]);
                    const pid_t writer = ::fork();
                    if (writer == 0) {
                      std::size_t sent = 0u;
                      while (sent < scaledBuf.size()) {
                        const ssize_t n = ::write(pipeFd[1], &scaledBuf[sent],
                                                  scaledBuf.size() - sent);
                        if (n <= 0) {
                          break;
                        }
                        sent += static_cast<std::size_t>(n);
                      }
                      ::close(pipeFd[1]);
                      ::_exit(0);
                    }
                    ::close(pipeFd[1]);
                    ::_exit(0);
                  } else if (mid > 0) {
                    ::close(pipeFd[1]);
                    ::waitpid(mid, nullptr, 0);
                    ::dup2(pipeFd[0], STDIN_FILENO);
                    ::close(pipeFd[0]);
                    char *const argv[] = {const_cast<char *>(exe),
                                          const_cast<char *>("-q"),
                                          const_cast<char *>("-"), nullptr};
                    ::execvp(exe, argv);
                    ::_exit(127);
                  } else {
                    ::close(pipeFd[0]);
                    ::close(pipeFd[1]);
                  }
                }
              }
            }
          }
        }
      }
      char *const argv[] = {const_cast<char *>(exe), const_cast<char *>("-q"),
                            const_cast<char *>(wavPath), nullptr};
      ::execvp(exe, argv);
    }
    ::_exit(127);
  }
  activePids_[freeSlot] = static_cast<int>(pid);
  return true;
#endif
}

// APRESENTACAO - O jogo emite eventos sonoros, sem depender do dispositivo de audio.
// Esta camada consome a fila e seleciona os efeitos. A coleta do escudo tem o
// som wow; moedas usam vozes independentes no Windows para permitir sobreposicao.
void AudioManager::consumeAndPlay(SoundEventQueue &queue) {
  const std::vector<SoundId> &pending = queue.pending();
  bool hasPowerUp = false;
  bool hasShield = false;
  bool hasRunEnd = false;
  for (std::size_t i = 0; i < pending.size(); ++i) {
    if (pending[i] == SoundId::ShieldCollect) {
      hasShield = true;
      continue;
    }
    if (pending[i] == SoundId::PowerUpCollect) {
      hasPowerUp = true;
      continue;
    }
    hasRunEnd = hasRunEnd || pending[i] == SoundId::Victory ||
                pending[i] == SoundId::GameOver;
    (void)play(pending[i]);
  }
  // Non-coin WinMM effects share one voice. Prefer collection over movement;
  // run-ending cues retain priority, and shield collection has its own cue.
  if ((hasPowerUp || hasShield) && !hasRunEnd) {
    (void)play(hasShield ? SoundId::ShieldCollect : SoundId::PowerUpCollect);
  }
  queue.clearPending();
}

void AudioManager::setMuted(bool muted) {
  muted_ = muted;
  if (muted_) {
#if defined(_WIN32) && !defined(PEGA_TOTO_HEADLESS_AUDIO)
    if (backend_ == AudioBackend::WinMM) {
      ::PlaySoundA(nullptr, nullptr, 0);
      if (coinVoices_) {
        for (HWAVEOUT device : coinVoices_->devices) {
          if (device) waveOutReset(device);
        }
      }
    }
#elif !defined(PEGA_TOTO_HEADLESS_AUDIO)
    reapFinishedVoices(true);
#endif
  }
}

bool AudioManager::toggleMute() {
  setMuted(!muted_);
  return muted_;
}

void AudioManager::setVolume(float volume) {
  if (std::isnan(volume)) {
    return;
  }
  const float clamped = clampUnit(volume);
  const int pct = static_cast<int>(std::floor(clamped * 100.0f + 0.5f));
  if (volumePercent() == pct) return;
  volume_ = static_cast<float>(pct) / 100.0f;
#if defined(_WIN32) && !defined(PEGA_TOTO_HEADLESS_AUDIO)
  if (backend_ == AudioBackend::WinMM) {
    rebuildScaledWindowsBuffers();
  }
#elif !defined(PEGA_TOTO_HEADLESS_AUDIO)
  if (volume_ <= 0.001f) {
    reapFinishedVoices(true);
  }
#endif
}

int AudioManager::volumePercent() const {
  return static_cast<int>(std::floor(clampUnit(volume_) * 100.0f + 0.5f));
}

float AudioManager::adjustVolume(float delta) {
  if (std::isnan(delta)) {
    return volume_;
  }
  setVolume(volume_ + delta);
  return volume_;
}

float AudioManager::stepVolumeDown(float step) {
  if (std::isnan(step) || step <= 0.0f) {
    return volume_;
  }
  return adjustVolume(-step);
}

float AudioManager::stepVolumeUp(float step) {
  if (std::isnan(step) || step <= 0.0f) {
    return volume_;
  }
  if (muted_) {
    setMuted(false);
  }
  return adjustVolume(step);
}

bool AudioManager::scaleWavPcm16Buffer(
    const std::vector<std::uint8_t> &rawWav, const WavHeaderInfo &info,
    float gain, std::vector<std::uint8_t> &outScaledWav) {
  if (!info.valid || info.audioFormat != 1u || info.bitsPerSample != 16u ||
      rawWav.empty()) {
    outScaledWav.clear();
    return false;
  }
  outScaledWav = rawWav;
  const float clampedGain = clampUnit(gain);
  if (clampedGain >= 0.999f) {
    return true;
  }
  const std::size_t start = static_cast<std::size_t>(info.dataOffset);
  if (start >= outScaledWav.size()) {
    outScaledWav.clear();
    return false;
  }
  const std::size_t end = std::min<std::size_t>(
      outScaledWav.size(), start + static_cast<std::size_t>(info.dataSize));
  for (std::size_t pos = start; pos + 1u < end; pos += 2u) {
    const std::int16_t sample = static_cast<std::int16_t>(
        static_cast<std::uint16_t>(outScaledWav[pos]) |
        (static_cast<std::uint16_t>(outScaledWav[pos + 1u]) << 8));
    const long scaled =
        static_cast<long>(static_cast<float>(sample) * clampedGain);
    const std::int16_t clamped = static_cast<std::int16_t>(
        std::max<long>(-32768L, std::min<long>(32767L, scaled)));
    const std::uint16_t u = static_cast<std::uint16_t>(clamped);
    outScaledWav[pos] = static_cast<std::uint8_t>(u & 0xFFu);
    outScaledWav[pos + 1u] = static_cast<std::uint8_t>((u >> 8) & 0xFFu);
  }
  return true;
}

#if defined(_WIN32) && !defined(PEGA_TOTO_HEADLESS_AUDIO)
void AudioManager::rebuildScaledWindowsBuffers() {
  closeCoinVoices();
  ::PlaySoundA(nullptr, nullptr, 0);
  const float gain = clampUnit(volume_);
  for (std::size_t i = 0; i < kSoundCount; ++i) {
    if (!assetAvailable_[i] || rawWavs_[i].empty()) {
      scaledWavs_[i].clear();
      continue;
    }
    if (!scaleWavPcm16Buffer(rawWavs_[i], wavInfos_[i], gain, scaledWavs_[i])) {
      scaledWavs_[i] = rawWavs_[i];
    }
  }
  initializeCoinVoices();
}
#endif

const char *AudioManager::backendName() const {
  switch (backend_) {
  case AudioBackend::PipeWire:
    return "PipeWire (pw-play)";
  case AudioBackend::PulseAudio:
    return "PulseAudio (paplay)";
  case AudioBackend::Alsa:
    return "ALSA (aplay)";
  case AudioBackend::AfPlay:
    return "macOS (afplay)";
  case AudioBackend::WinMM:
    return "WinMM (PlaySound)";
  case AudioBackend::Null:
  default:
    return "Null (Headless/Silent)";
  }
}

} // namespace paw
