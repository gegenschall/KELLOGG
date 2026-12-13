#include "audio/tfmx_synthesizer.h"

#include <array>
#include <atomic>
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <new>
#include <span>
#include <stdexcept>
#include <string_view>
#include <thread>
#include <vector>

#include "assets/asset_loaders.h"
#include "assets/asset_types.h"
#include "assets/tfmx.h"
#include "assets/zip_implode.h"
#include "audio/audio_catalog.h"
#include "audio/tfmx_module_builder.h"
#include "support/original_data.h"

#if defined(__has_feature)
#if __has_feature(address_sanitizer) || __has_feature(thread_sanitizer)
#define KELLOGG_ALLOC_HOOK_DISABLED 1
#endif
#endif
#if !defined(KELLOGG_ALLOC_HOOK_DISABLED) && \
  (defined(__SANITIZE_ADDRESS__) || defined(__SANITIZE_THREAD__))
#define KELLOGG_ALLOC_HOOK_DISABLED 1
#endif

#if !defined(KELLOGG_ALLOC_HOOK_DISABLED)
namespace {

thread_local bool g_forbid_heap_alloc = false;
thread_local std::size_t g_forbidden_alloc_count = 0;

struct ScopedNoHeapAlloc {
  ScopedNoHeapAlloc() noexcept {
    g_forbidden_alloc_count = 0;
    g_forbid_heap_alloc = true;
  }

  ~ScopedNoHeapAlloc() noexcept {
    g_forbid_heap_alloc = false;
  }

  ScopedNoHeapAlloc(const ScopedNoHeapAlloc&) = delete;
  ScopedNoHeapAlloc& operator=(const ScopedNoHeapAlloc&) = delete;
};

}  // namespace

void* operator new(std::size_t size) {
  if (g_forbid_heap_alloc) {
    ++g_forbidden_alloc_count;
  }

  void* ptr = std::malloc(size == 0U ? 1U : size);
  if (ptr == nullptr) {
    throw std::bad_alloc();
  }

  return ptr;
}

void operator delete(void* ptr) noexcept {
  std::free(ptr);
}

void operator delete(void* ptr, std::size_t /*size*/) noexcept {
  std::free(ptr);
}
#endif

namespace kellogg::audio {
namespace {

int PeakAmplitude(std::span<const std::int16_t> pcm) {
  int peak = 0;
  for (const std::int16_t sample : pcm) {
    const int magnitude = std::abs(static_cast<int>(sample));
    if (magnitude > peak) {
      peak = magnitude;
    }
  }

  return peak;
}

std::uint32_t ReadBe32(std::span<const std::uint8_t> buf, std::size_t off) {
  return (static_cast<std::uint32_t>(buf[off]) << 24U) |
         (static_cast<std::uint32_t>(buf[off + 1U]) << 16U) |
         (static_cast<std::uint32_t>(buf[off + 2U]) << 8U) |
         static_cast<std::uint32_t>(buf[off + 3U]);
}

assets::TfmxBank BuildMinimalSyntheticBank() {
  assets::TfmxBank bank;
  bank.song_data.assign(assets::kTfmxMinHeaderSize + 0x40U, 0U);
  const std::string_view magic = "TFMX-SONG ";
  for (std::size_t i = 0; i < magic.size(); ++i) {
    bank.song_data[i] = static_cast<std::uint8_t>(magic[i]);
  }

  // Minimal valid layout:
  //   0x200..0x20F: 1 trackstep (pattern 0 on track 0, empty on 1..7)
  //   0x210..0x21F: pattern 0 (wait 1, 0xF4 stop, 0xF0 end)
  //   0x220..0x223: pattern table (1 entry -> 0x210)
  //   0x224..0x227: macro table (1 entry -> 0x228)
  //   0x228..0x22B: macro 0 (0x07 stop)
  bank.trackstep_offset = 0x200U;
  bank.pattern_table_offset = 0x220U;
  bank.macro_table_offset = 0x224U;
  bank.subsong_start[0] = 0U;
  bank.subsong_end[0] = 0U;
  bank.subsong_tempo[0] = 5U;

  // Big-endian header subsong tempo for subsong 0.
  bank.song_data[0x181] = 5U;
  // Trackstep 0: track 0 = pattern 0, tracks 1..7 = 0xFF (unused track).
  for (int t = 1; t < 8; ++t) {
    bank.song_data[0x200U + static_cast<std::size_t>(t * 2)] = 0xFFU;
  }

  // Pattern 0 at 0x210: 0xF3 wait 1, 0xF4 stop, 0xF0 end.
  bank.song_data[0x210] = 0xF3U;
  bank.song_data[0x211] = 0x01U;
  bank.song_data[0x214] = 0xF4U;
  bank.song_data[0x218] = 0xF0U;

  // Pattern table at 0x220 -> 0x210 (big-endian).
  bank.song_data[0x222] = 0x02U;
  bank.song_data[0x223] = 0x10U;

  // Macro table at 0x224 -> 0x228 (big-endian).
  bank.song_data[0x226] = 0x02U;
  bank.song_data[0x227] = 0x28U;

  // Macro 0 at 0x228: 0x07 (stop macro).
  bank.song_data[0x228] = 0x07U;

  bank.sfx_entries.push_back(
    {
      .note = 24,
      .macro = 0,
      .volume = 15,
      .channel = 3,
      .detune = 0,
      .priority = 10,
      .duration = 50,
    }
  );
  bank.sample_data.assign(64U, std::int8_t{0});
  return bank;
}

TEST_CASE("AudioCatalog exposes valid metadata without original data") {
  const auto& urwald2 = MusicSpec(MusicTrack::kUrwald2);
  REQUIRE(urwald2.bank == assets::AudioBankId::kOngame2);
  REQUIRE(urwald2.subsong == 1);
  REQUIRE(SubsongLabel(assets::AudioBankId::kOngame2, 1) == urwald2.label);
  REQUIRE(
    SfxLabel(
      assets::AudioBankId::kOngame2,
      static_cast<std::size_t>(SfxId::kJump)
    ) == "Player Jump"
  );

  // Character fanfares match START.EXE FUN_1000_094f (including Toucan/Coco
  // subsong swap quirk).
  const auto tony = CharacterFanfare(assets::CharacterId::kTony);
  REQUIRE(tony.track == MusicTrack::kTonyFanfare);
  REQUIRE(tony.duration_frames == kTonyFanfareFrames);
  REQUIRE(MusicSpec(tony.track).subsong == 2);

  const auto smacks = CharacterFanfare(assets::CharacterId::kSmacks);
  REQUIRE(smacks.track == MusicTrack::kSmacksFanfare);
  REQUIRE(smacks.duration_frames == kSmacksFanfareFrames);
  REQUIRE(MusicSpec(smacks.track).subsong == 11);

  const auto toucan = CharacterFanfare(assets::CharacterId::kToucan);
  REQUIRE(toucan.track == MusicTrack::kToucanFanfare);
  REQUIRE(toucan.duration_frames == kToucanFanfareFrames);
  REQUIRE(MusicSpec(toucan.track).subsong == 13);

  const auto coco = CharacterFanfare(assets::CharacterId::kCoco);
  REQUIRE(coco.track == MusicTrack::kCocoFanfare);
  REQUIRE(coco.duration_frames == kCocoFanfareFrames);
  REQUIRE(MusicSpec(coco.track).subsong == 12);
}

TEST_CASE(
  "TFHD builders validate headers and order SFX track table before patterns"
) {
  assets::TfmxBank too_short;
  too_short.song_data.assign(16U, 0U);
  REQUIRE_THROWS_AS(WrapMusicAsTfhd(too_short), std::invalid_argument);
  REQUIRE_THROWS_AS(BuildSfxModuleAsTfhd(too_short), std::invalid_argument);

  const assets::TfmxBank bank = BuildMinimalSyntheticBank();
  const auto music_tfhd = WrapMusicAsTfhd(bank);
  REQUIRE(music_tfhd.size() > 18U + bank.song_data.size());
  REQUIRE(music_tfhd[0] == 'T');
  REQUIRE(music_tfhd[1] == 'F');
  REQUIRE(music_tfhd[2] == 'H');
  REQUIRE(music_tfhd[3] == 'D');

  // Verify 0xF4 in pattern 0 was redirected to goto (0xF2) tail pattern 1.
  const std::size_t mdat_off = 18U;
  REQUIRE(music_tfhd[mdat_off + 0x214U] == 0xF2U);
  REQUIRE(music_tfhd[mdat_off + 0x215U] == 0x01U);

  // Verify SFX builder places track table before pattern 0 so trackTableEnd >
  // trackTable without unsigned underflow.
  const auto sfx_tfhd = BuildSfxModuleAsTfhd(bank);
  const std::uint32_t ts_off = ReadBe32(sfx_tfhd, mdat_off + 0x1D0U);
  const std::uint32_t pt_off = ReadBe32(sfx_tfhd, mdat_off + 0x1D4U);
  const std::uint32_t pat0_off = ReadBe32(sfx_tfhd, mdat_off + pt_off);
  REQUIRE(ts_off < pat0_off);
  REQUIRE(pat0_off < pt_off);
}

TEST_CASE(
  "RenderStereoS16 is allocation-free and thread-safe on synthetic bank"
) {
  const assets::TfmxBank bank = BuildMinimalSyntheticBank();
  TfmxSynthesizer synth(kDefaultSampleRate);
  synth.LoadMusicBank(bank);
  synth.LoadSfxBank(bank);
  REQUIRE(synth.SubsongCount() >= 1);
  REQUIRE(synth.SfxCount() == 1U);
  REQUIRE(synth.PlaySubsong(0, true));
  REQUIRE(synth.TriggerSfx(0));

  std::array<std::int16_t, 1024> pcm{};
#if !defined(KELLOGG_ALLOC_HOOK_DISABLED)
  {
    ScopedNoHeapAlloc guard;
    for (int i = 0; i < 8; ++i) {
      synth.RenderStereoS16(pcm);
    }
    REQUIRE(g_forbidden_alloc_count == 0U);
  }
#else
  synth.RenderStereoS16(pcm);
#endif

  // Exercise concurrent game-thread calls against audio-thread rendering
  // (primary target for ThreadSanitizer).
  std::atomic<bool> stop{false};
  std::thread audio_thread([&]() {
    std::array<std::int16_t, 512> buf{};
    while (!stop.load(std::memory_order_relaxed)) {
      synth.RenderStereoS16(buf);
    }
  });

  for (int i = 0; i < 20; ++i) {
    (void)synth.PlaySubsong(0, (i % 2) == 0);
    (void)synth.TriggerSfx(0);
    synth.SetMusicLoop((i % 2) == 1);
  }

  stop.store(true, std::memory_order_relaxed);
  audio_thread.join();
  synth.StopMusic();
  synth.StopSfx();
}

TEST_CASE(
  "TfmxSynthesizer plays all subsongs across TITEL2, TITEL, ONGAME2",
  "[original_data]"
) {
  KELLOGG_REQUIRE_ORIGINAL_ARCHIVE(archive);

  TfmxSynthesizer synth(kDefaultSampleRate);

  struct BankExpectation {
    assets::AudioBankId id;
    int expected_subsongs;
  };

  constexpr std::array<BankExpectation, 3> kBanks = {{
    {assets::AudioBankId::kTitel2, 2},
    {assets::AudioBankId::kTitel, 3},
    {assets::AudioBankId::kOngame2, 14},
  }};

  std::vector<std::int16_t> pcm(
    static_cast<std::size_t>(kDefaultSampleRate * kAudioChannels)
  );

  for (const auto& entry : kBanks) {
    const auto bank = assets::LoadAudioBank(archive, entry.id);
    synth.LoadMusicBank(bank);
    synth.LoadSfxBank(bank);
    REQUIRE(synth.SubsongCount() == entry.expected_subsongs);

    for (int subsong = 0; subsong < entry.expected_subsongs; ++subsong) {
      REQUIRE(synth.PlaySubsong(subsong, true));
      REQUIRE(synth.IsMusicPlaying());
      REQUIRE(synth.CurrentSubsong() == subsong);

      synth.RenderStereoS16(pcm);
      REQUIRE(PeakAmplitude(pcm) > 1000);
    }
  }

  // Disabling music runs a short (~256-frame) de-click fade, after which all
  // output is strictly silent.
  synth.SetMusicEnabled(false);
  synth.RenderStereoS16(pcm);
  REQUIRE(
    PeakAmplitude(std::span<const std::int16_t>(pcm).subspan(1024U)) == 0
  );
  synth.RenderStereoS16(pcm);
  REQUIRE(PeakAmplitude(pcm) == 0);
}

TEST_CASE(
  "TfmxSynthesizer triggers all 18 ONGAME2 SFX and keeps TITEL music playing",
  "[original_data]"
) {
  KELLOGG_REQUIRE_ORIGINAL_ARCHIVE(archive);

  const auto titel =
    assets::LoadAudioBank(archive, assets::AudioBankId::kTitel);
  const auto ongame2 =
    assets::LoadAudioBank(archive, assets::AudioBankId::kOngame2);

  TfmxSynthesizer synth(kDefaultSampleRate);
  synth.LoadMusicBank(titel);
  synth.LoadSfxBank(ongame2);
  REQUIRE(synth.SubsongCount() == 3);
  REQUIRE(synth.SfxCount() == 18U);

  // Triggering ONGAME2 SFX while TITEL music plays must keep TITEL active.
  REQUIRE(synth.PlaySubsong(0, true));
  REQUIRE(synth.TriggerSfx(0));
  REQUIRE(synth.IsMusicPlaying());
  REQUIRE(synth.CurrentSubsong() == 0);
  REQUIRE(synth.IsSfxPlaying());

  synth.StopMusic();
  std::vector<std::int16_t> pcm(
    static_cast<std::size_t>(kDefaultSampleRate * kAudioChannels)
  );
  // Drain music fade-out before checking pure SFX output.
  synth.RenderStereoS16(pcm);

  for (std::size_t sfx = 0; sfx < synth.SfxCount(); ++sfx) {
    synth.StopSfx();
    REQUIRE(synth.TriggerSfx(sfx));
    REQUIRE(synth.IsSfxPlaying());

    synth.RenderStereoS16(pcm);
    REQUIRE(PeakAmplitude(pcm) > 1000);
  }

  synth.StopSfx();
  synth.SetSfxEnabled(false);
  REQUIRE_FALSE(synth.TriggerSfx(0));
  synth.RenderStereoS16(pcm);
  REQUIRE(PeakAmplitude(pcm) == 0);
}

TEST_CASE(
  "TFHD module builders produce valid modules for ONGAME2",
  "[original_data]"
) {
  KELLOGG_REQUIRE_ORIGINAL_ARCHIVE(archive);

  const auto bank =
    assets::LoadAudioBank(archive, assets::AudioBankId::kOngame2);
  const auto music_tfhd = WrapMusicAsTfhd(bank);
  REQUIRE(
    music_tfhd.size() >= 18U + bank.song_data.size() + bank.sample_data.size()
  );
  REQUIRE(music_tfhd[0] == 'T');
  REQUIRE(music_tfhd[1] == 'F');
  REQUIRE(music_tfhd[2] == 'H');
  REQUIRE(music_tfhd[3] == 'D');

  const auto sfx_tfhd = BuildSfxModuleAsTfhd(bank);
  REQUIRE(sfx_tfhd.size() > music_tfhd.size());
}

TEST_CASE(
  "TfmxSynthesizer stops after single pass when loop is disabled live",
  "[original_data]"
) {
  KELLOGG_REQUIRE_ORIGINAL_ARCHIVE(archive);

  const auto bank =
    assets::LoadAudioBank(archive, assets::AudioBankId::kTitel2);
  TfmxSynthesizer synth(kDefaultSampleRate);
  synth.LoadMusicBank(bank);
  synth.LoadSfxBank(bank);

  REQUIRE(synth.PlaySubsong(0, true));
  synth.SetMusicLoop(false);

  std::vector<std::int16_t> pcm(
    static_cast<std::size_t>(kDefaultSampleRate * kAudioChannels)
  );
  for (int sec = 0; sec < 15 && synth.IsMusicPlaying(); ++sec) {
    synth.RenderStereoS16(pcm);
  }

  REQUIRE_FALSE(synth.IsMusicPlaying());
}

TEST_CASE(
  "One-shot jingles with pattCmd_Stop sustain past pattern end and decay",
  "[original_data]"
) {
  KELLOGG_REQUIRE_ORIGINAL_ARCHIVE(archive);

  const auto bank =
    assets::LoadAudioBank(archive, assets::AudioBankId::kTitel2);
  TfmxSynthesizer synth(kDefaultSampleRate);
  synth.LoadMusicBank(bank);
  synth.LoadSfxBank(bank);

  REQUIRE(synth.PlaySubsong(1, false));
  std::vector<std::int16_t> pcm(
    static_cast<std::size_t>(kDefaultSampleRate * kAudioChannels)
  );

  // Seconds 1..5 must remain active and audible (Factor 5 logo swoosh).
  int peak_at_4s = 0;
  for (int sec = 1; sec <= 5; ++sec) {
    synth.RenderStereoS16(pcm);
    REQUIRE(synth.IsMusicPlaying());
    if (sec == 4) {
      peak_at_4s = PeakAmplitude(pcm);
    }
  }

  REQUIRE(peak_at_4s > 2000);

  // Subsequent seconds decay smoothly to silence and stop cleanly.
  int last_peak = peak_at_4s;
  for (int sec = 6; sec <= 12 && synth.IsMusicPlaying(); ++sec) {
    synth.RenderStereoS16(pcm);
    last_peak = PeakAmplitude(pcm);
  }

  REQUIRE_FALSE(synth.IsMusicPlaying());
  REQUIRE(last_peak == 0);
}

TEST_CASE(
  "TfmxSynthesizer matches golden PCM CRC-32 across TITEL, TITEL2, and ONGAME2",
  "[original_data]"
) {
  KELLOGG_REQUIRE_ORIGINAL_ARCHIVE(archive);

  auto render_crc = [&](assets::AudioBankId bank_id, int subsong) {
    const auto bank = assets::LoadAudioBank(archive, bank_id);
    TfmxSynthesizer synth(kDefaultSampleRate);
    synth.LoadMusicBank(bank);
    synth.LoadSfxBank(bank);
    REQUIRE(synth.PlaySubsong(subsong, true));

    // Render 0.5 s of stereo S16 PCM and serialize little-endian for a
    // host-endian-independent CRC-32.
    constexpr std::size_t kFrames = 24000;
    std::vector<std::int16_t> pcm(
      kFrames * static_cast<std::size_t>(kAudioChannels)
    );
    synth.RenderStereoS16(pcm);

    std::vector<std::uint8_t> bytes;
    bytes.reserve(pcm.size() * 2U);
    for (const std::int16_t sample : pcm) {
      const auto u = static_cast<std::uint16_t>(sample);
      bytes.push_back(static_cast<std::uint8_t>(u & 0xFFU));
      bytes.push_back(static_cast<std::uint8_t>((u >> 8U) & 0xFFU));
    }

    return assets::ComputeCrc32(bytes);
  };

  REQUIRE(render_crc(assets::AudioBankId::kTitel, 0) == 0x571990EFU);
  REQUIRE(render_crc(assets::AudioBankId::kTitel2, 1) == 0x77CDDE49U);
  REQUIRE(render_crc(assets::AudioBankId::kOngame2, 0) == 0xBA3F6F18U);
}

}  // namespace
}  // namespace kellogg::audio
