#include "tools/inspector/asset_inspector.h"

#include <SDL3/SDL.h>
#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "assets/floppy_archive.h"
#include "assets/game_ids.h"
#include "assets/ico.h"
#include "assets/level.h"
#include "assets/level_loader.h"
#include "assets/pcc.h"
#include "assets/srb.h"
#include "assets/tfmx.h"
#include "assets/tile_bank.h"
#include "audio/audio_catalog.h"
#include "audio/tfmx_synthesizer.h"
#include "engine/blitter.h"
#include "engine/framebuffer.h"
#include "platform/audio_output.h"
#include "platform/file_dialog.h"
#include "platform/sdl_session.h"
#include "platform/system.h"
#include "presentation/font_renderer.h"
#include "presentation/hud_renderer.h"
#include "presentation/palette.h"
#include "presentation/screen_layout.h"
#include "presentation/sprite_renderer.h"
#include "presentation/surface_views.h"
#include "presentation/tile_map_renderer.h"
#include "presentation/water_line.h"

namespace kellogg::tools {
namespace {

constexpr std::uint8_t kClearColor = 20;
constexpr std::uint8_t kOpaqueAlpha = 255;
constexpr std::int32_t kEventWaitMs = 16;

constexpr float kLeftPaneWidth = 220.0F;
constexpr float kUiFontSize = 15.0F;
constexpr float kUiRounding = 3.0F;
constexpr float kPaletteSwatchSize = 16.0F;
constexpr float kPaletteSwatchGap = 2.0F;
constexpr int kPaletteGridCols = 16;
constexpr int kPaletteGridRows = 16;
constexpr int kTileSheetCols = 16;
constexpr int kMaxZoomPcc = 4;
constexpr int kMaxZoomSrb = 6;
constexpr int kMaxZoomIco = 4;
constexpr int kMaxZoomLevel = 3;
constexpr int kDefaultZoomPcc = 2;
constexpr int kDefaultZoomSrb = 3;
constexpr int kDefaultZoomIco = 2;
constexpr int kDefaultZoomLevel = 2;
constexpr int kDefaultLevelPreviewW = 320;
constexpr int kDefaultLevelPreviewH = 200;
constexpr int kMinLevelPreviewW = 160;
constexpr int kMinLevelPreviewH = 120;
constexpr int kMaxLevelPreviewDim = 2048;
constexpr int kFontPreviewW = 320;
constexpr int kSmallFontPreviewH = 24;
constexpr int kLargeFontPreviewH = 36;
constexpr int kSmallFontPreviewY = 8;
constexpr int kLargeFontPreviewY = 10;
constexpr int kFontPaddingX = 8;
constexpr int kFontCenterX = kFontPreviewW / 2;
constexpr int kHudZoom = 2;
constexpr int kFontZoom = 2;
constexpr int kMinWorld = 1;
constexpr int kMaxWorld = static_cast<int>(assets::kWorldCount);
constexpr int kCharacterCount = static_cast<int>(assets::kCharacterCount);
constexpr int kHalfDivisor = 2;
constexpr int kArchiveTableCols = 3;
constexpr int kSubsongTableCols = 6;
constexpr int kSfxTableCols = 10;
constexpr int kDefaultHudFlakes = 25;
constexpr int kDefaultHudScore = 1250;
constexpr int kMaxFlakes = 999;
constexpr int kMaxScore = 999999;
constexpr int kMaxHalfHearts = 12;
constexpr int kMaxLives = 9;
constexpr int kMaxTimer = 599;
constexpr std::size_t kExtensionLength = 4U;
constexpr std::size_t kSearchBufSize = 64;
constexpr std::size_t kTextBufSize = 64;
constexpr std::size_t kPcmWindowDefault = 2048;
constexpr std::size_t kPcmWindowMin = 128;
constexpr std::size_t kPcmWindowMax = 8192;
constexpr float kPcmPlotHeight = 160.0F;
constexpr float kPcmMinVal = -128.0F;
constexpr float kPcmMaxVal = 127.0F;
constexpr std::size_t kScopeSamples = 1024;
constexpr float kScopePlotHeight = 72.0F;
constexpr float kScopeScale = 1.0F / 32768.0F;
constexpr float kScopeMinVal = -1.0F;
constexpr float kScopeMaxVal = 1.0F;
constexpr float kCrosshairThickness = 1.5F;
constexpr float kOverlayThickness = 1.5F;
constexpr float kEntityMarkerRadius = 4.0F;
constexpr float kSpawnMarkerRadius = 5.0F;
constexpr float kHoverDistThreshold = 8.0F;
constexpr float kMetaDotRadius = 2.0F;
constexpr float kTileHalf = 8.0F;
constexpr float kTurnaroundInset = 3.0F;
constexpr float kCeilingBarHeight = 3.0F;
constexpr float kCheckerCellSize = 12.0F;
constexpr ImU32 kColorCheckerLight = IM_COL32(64, 64, 64, 255);
constexpr ImU32 kColorCheckerDark = IM_COL32(40, 40, 40, 255);
constexpr ImU32 kColorCrosshair = IM_COL32(255, 64, 64, 255);
constexpr ImU32 kColorWaterLine = IM_COL32(64, 220, 255, 255);
constexpr ImU32 kColorWall = IM_COL32(255, 60, 60, 200);
constexpr ImU32 kColorCeiling = IM_COL32(255, 165, 0, 220);
constexpr ImU32 kColorClimbable = IM_COL32(60, 220, 80, 70);
constexpr ImU32 kColorTurnaround = IM_COL32(255, 255, 40, 220);
constexpr ImU32 kColorMeta = IM_COL32(255, 64, 255, 220);
constexpr ImU32 kColorSpawn = IM_COL32(0, 255, 255, 255);
constexpr ImU32 kColorEntity = IM_COL32(255, 220, 40, 220);
constexpr ImVec4 kColorErrorText{1.0F, 0.4F, 0.4F, 1.0F};

constexpr int kArchiveFilterAll = 0;
constexpr int kArchiveFilterPcc = 1;
constexpr int kArchiveFilterSrb = 2;
constexpr int kArchiveFilterIco = 3;
constexpr int kArchiveFilterMap = 4;
constexpr int kArchiveFilterAre = 5;
constexpr int kArchiveFilterAudio = 6;
constexpr int kArchiveFilterCount = 7;

constexpr std::array<const char*, kArchiveFilterCount> kArchiveFilterLabels = {
  "All",
  ".PCC",
  ".SRB",
  ".ICO",
  ".MAP",
  ".ARE",
  ".TFX/.SAM",
};

std::array<const char*, assets::kCharacterCount> CharacterLabels() noexcept {
  return {
    assets::CharacterSpec(assets::CharacterId::kTony).display_name.data(),
    assets::CharacterSpec(assets::CharacterId::kSmacks).display_name.data(),
    assets::CharacterSpec(assets::CharacterId::kToucan).display_name.data(),
    assets::CharacterSpec(assets::CharacterId::kCoco).display_name.data(),
  };
}

std::array<const char*, assets::kWorldCount> WorldLabels() noexcept {
  return {
    assets::WorldSpec(assets::WorldId::kWorld1).display_name.data(),
    assets::WorldSpec(assets::WorldId::kWorld2).display_name.data(),
    assets::WorldSpec(assets::WorldId::kWorld3).display_name.data(),
  };
}

struct AudioScope {
  mutable std::mutex mutex;
  std::array<float, kScopeSamples> left{};
  std::array<float, kScopeSamples> right{};
  std::size_t write_pos = 0;

  void PushStereoS16(std::span<const std::int16_t> pcm) noexcept {
    std::unique_lock lock(mutex, std::try_to_lock);
    if (!lock.owns_lock()) {
      return;
    }

    const std::size_t frames =
      pcm.size() / static_cast<std::size_t>(audio::kAudioChannels);

    for (std::size_t i = 0; i < frames; ++i) {
      const std::size_t base =
        i * static_cast<std::size_t>(audio::kAudioChannels);
      left[write_pos] = static_cast<float>(pcm[base]) * kScopeScale;
      right[write_pos] = static_cast<float>(pcm[base + 1U]) * kScopeScale;
      write_pos = (write_pos + 1U) % kScopeSamples;
    }
  }

  void CopyLatest(
    std::array<float, kScopeSamples>& out_left,
    std::array<float, kScopeSamples>& out_right
  ) const noexcept {
    std::scoped_lock lock(mutex);
    const auto split = static_cast<std::ptrdiff_t>(write_pos);
    std::rotate_copy(
      left.begin(),
      left.begin() + split,
      left.end(),
      out_left.begin()
    );
    std::rotate_copy(
      right.begin(),
      right.begin() + split,
      right.end(),
      out_right.begin()
    );
  }
};

enum class InspectorTab {
  kArchive,
  kPcc,
  kSrb,
  kIco,
  kLevel,
  kFontsHud,
  kAudio,
};

void DrawPixelArtImage(SDL_Texture* texture, ImVec2 size) {
  ImDrawList* dl = ImGui::GetWindowDrawList();
  const ImGuiPlatformIO& platform_io = ImGui::GetPlatformIO();
  if (platform_io.DrawCallback_SetSamplerNearest != nullptr) {
    dl->AddCallback(platform_io.DrawCallback_SetSamplerNearest, nullptr);
  }

  ImGui::Image(
    static_cast<ImTextureID>(reinterpret_cast<std::uintptr_t>(texture)),
    size
  );
  if (platform_io.DrawCallback_ResetRenderState != nullptr) {
    dl->AddCallback(platform_io.DrawCallback_ResetRenderState, nullptr);
  }
}

bool SelectableOnClickOrFocus(
  const char* label,
  bool selected,
  bool list_focused
) {
  const bool clicked = ImGui::Selectable(label, selected);
  if (selected) {
    ImGui::SetItemDefaultFocus();
  }

  return clicked || (list_focused && ImGui::IsItemFocused() && !selected);
}

void DrawCheckerboard(
  ImDrawList* draw_list,
  ImVec2 origin,
  float width,
  float height
) {
  for (float y = 0.0F; y < height; y += kCheckerCellSize) {
    const int row = static_cast<int>(y / kCheckerCellSize);
    const float y1 = std::min(y + kCheckerCellSize, height);
    for (float x = 0.0F; x < width; x += kCheckerCellSize) {
      const int col = static_cast<int>(x / kCheckerCellSize);
      const float x1 = std::min(x + kCheckerCellSize, width);
      const ImU32 color =
        ((row + col) & 1) == 0 ? kColorCheckerLight : kColorCheckerDark;
      draw_list->AddRectFilled(
        ImVec2(origin.x + x, origin.y + y),
        ImVec2(origin.x + x1, origin.y + y1),
        color
      );
    }
  }
}

bool ContainsCaseInsensitive(
  std::string_view haystack,
  std::string_view needle
) noexcept {
  if (needle.empty()) {
    return true;
  }

  return !std::ranges::search(haystack, needle, [](char a, char b) noexcept {
    return std::toupper(static_cast<unsigned char>(a)) ==
           std::toupper(static_cast<unsigned char>(b));
  }).empty();
}

struct PreviewTexture {
  platform::TextureHandle handle{nullptr, &SDL_DestroyTexture};
  int width = 0;
  int height = 0;
  std::vector<std::uint32_t> rgba_scratch;

  void Upload(
    SDL_Renderer* renderer,
    int w,
    int h,
    std::span<const std::uint32_t> pixels
  ) {
    if (renderer == nullptr || w <= 0 || h <= 0) {
      return;
    }

    if (!handle || width != w || height != h) {
      handle.reset(SDL_CreateTexture(
        renderer,
        SDL_PIXELFORMAT_ABGR8888,
        SDL_TEXTUREACCESS_STREAMING,
        w,
        h
      ));
      if (!handle) {
        width = 0;
        height = 0;
        return;
      }

      SDL_SetTextureScaleMode(handle.get(), SDL_SCALEMODE_NEAREST);
      SDL_SetTextureBlendMode(handle.get(), SDL_BLENDMODE_BLEND);
      width = w;
      height = h;
    }

    const int pitch = w * static_cast<int>(sizeof(std::uint32_t));
    SDL_UpdateTexture(handle.get(), nullptr, pixels.data(), pitch);
  }

  template <typename PostResolve>
  void Upload(
    SDL_Renderer* renderer,
    const engine::Framebuffer& fb,
    const engine::RgbaPalette& palette,
    PostResolve&& post_resolve
  ) {
    const std::size_t pixel_count = static_cast<std::size_t>(fb.Width()) *
                                    static_cast<std::size_t>(fb.Height());
    rgba_scratch.resize(pixel_count);
    fb.ResolveAbgr8888(palette, rgba_scratch);
    post_resolve(std::span<std::uint32_t>(rgba_scratch));
    Upload(renderer, fb.Width(), fb.Height(), rgba_scratch);
  }

  void Upload(
    SDL_Renderer* renderer,
    const engine::Framebuffer& fb,
    const engine::RgbaPalette& palette
  ) {
    Upload(renderer, fb, palette, [](std::span<std::uint32_t>) {});
  }
};

void DrawPaletteGrid(
  const assets::VgaPalette6& pal6,
  const engine::RgbaPalette& pal8
) {
  ImDrawList* draw_list = ImGui::GetWindowDrawList();
  const ImVec2 origin = ImGui::GetCursorScreenPos();
  const float cell = kPaletteSwatchSize + kPaletteSwatchGap;
  const float total_w = cell * static_cast<float>(kPaletteGridCols);
  const float total_h = cell * static_cast<float>(kPaletteGridRows);

  ImGui::InvisibleButton("##palette_grid", ImVec2(total_w, total_h));
  const bool hovered = ImGui::IsItemHovered();
  const ImVec2 mouse = ImGui::GetMousePos();
  int hovered_index = -1;

  for (int row = 0; row < kPaletteGridRows; ++row) {
    for (int col = 0; col < kPaletteGridCols; ++col) {
      const int idx = row * kPaletteGridCols + col;
      const auto& c = pal8[static_cast<std::size_t>(idx)];
      const ImVec2 p0(
        origin.x + static_cast<float>(col) * cell,
        origin.y + static_cast<float>(row) * cell
      );
      const ImVec2 p1(p0.x + kPaletteSwatchSize, p0.y + kPaletteSwatchSize);
      draw_list->AddRectFilled(p0, p1, IM_COL32(c.r, c.g, c.b, kOpaqueAlpha));
      if (
        hovered && mouse.x >= p0.x && mouse.x <= p1.x && mouse.y >= p0.y &&
        mouse.y <= p1.y
      ) {
        hovered_index = idx;
        draw_list->AddRect(
          p0,
          p1,
          IM_COL32(kOpaqueAlpha, kOpaqueAlpha, kOpaqueAlpha, kOpaqueAlpha)
        );
      }
    }
  }

  if (hovered_index >= 0) {
    const auto idx = static_cast<std::size_t>(hovered_index);
    const auto& c6 = pal6[idx];
    const auto& c8 = pal8[idx];
    ImGui::BeginTooltip();
    ImGui::Text(
      "Index %d (0x%02X)\nVGA6: (%u, %u, %u)\nRGB8: (%u, %u, %u)",
      hovered_index,
      hovered_index,
      static_cast<unsigned>(c6.r),
      static_cast<unsigned>(c6.g),
      static_cast<unsigned>(c6.b),
      static_cast<unsigned>(c8.r),
      static_cast<unsigned>(c8.g),
      static_cast<unsigned>(c8.b)
    );
    ImGui::EndTooltip();
  }
}

}  // namespace

struct AssetInspector::State {
  std::optional<assets::FloppyArchive> archive;
  platform::SdlSession sdl;
  platform::WindowHandle window;
  platform::RendererHandle renderer;
  std::filesystem::path pref_dir;
  std::filesystem::path last_dialog_location;
  std::string load_error;
  bool open_file_dialog_requested = false;
  bool imgui_initialized = false;
  bool running = true;

  std::vector<std::string> all_files;
  std::vector<std::string> pcc_files;
  std::vector<std::string> srb_files;
  std::vector<std::string> ico_files;
  std::vector<std::string> level_stems;

  InspectorTab requested_tab = InspectorTab::kArchive;
  bool has_tab_request = false;

  // Archive tab.
  int archive_filter = kArchiveFilterAll;
  std::array<char, kSearchBufSize> archive_search{};

  // PCC tab.
  int pcc_index = 0;
  bool pcc_stitched_title = false;
  int pcc_zoom = kDefaultZoomPcc;
  bool pcc_dirty = true;
  assets::VgaPalette6 pcc_pal6{};
  engine::RgbaPalette pcc_pal8{};
  PreviewTexture pcc_tex;

  // SRB tab.
  int srb_index = 0;
  int srb_frame_index = 0;
  int srb_world = kMinWorld;
  int srb_char = 0;
  int srb_zoom = kDefaultZoomSrb;
  bool srb_underwater = false;
  bool srb_white_flash = false;
  bool srb_show_hotspot = true;
  bool srb_sheet_dirty = true;
  bool srb_tex_dirty = true;
  assets::SpriteSheet srb_sheet;
  PreviewTexture srb_tex;

  // ICO tab.
  int ico_index = 0;
  bool ico_combined_bank = false;
  bool ico_include_boss_snake = false;
  int ico_world = kMinWorld;
  int ico_char = 0;
  int ico_zoom = kDefaultZoomIco;
  bool ico_underwater = false;
  bool ico_dirty = true;
  int ico_tile_count = 0;
  PreviewTexture ico_tex;

  // Level tab.
  int level_index = 1;
  int level_char = 0;
  int level_cam_x = 0;
  int level_cam_y = 0;
  float level_drag_rem_x = 0.0F;
  float level_drag_rem_y = 0.0F;
  int level_view_w = kDefaultLevelPreviewW;
  int level_view_h = kDefaultLevelPreviewH;
  int level_zoom = kDefaultZoomLevel;
  bool level_data_dirty = true;
  bool level_render_dirty = true;
  bool ov_water = true;
  bool ov_walls = false;
  bool ov_ceilings = false;
  bool ov_climbable = false;
  bool ov_turnaround = false;
  bool ov_meta = false;
  bool ov_spawns = true;
  bool ov_entities = true;
  assets::TileMap level_map;
  assets::AreaData level_area;
  assets::TileBank level_bank;
  engine::RgbaPalette level_pal{};
  engine::Framebuffer level_fb{kDefaultLevelPreviewW, kDefaultLevelPreviewH};
  PreviewTexture level_tex;

  // Fonts & HUD tab.
  bool fonts_loaded = false;
  bool fonts_dirty = true;
  bool hud_dirty = true;
  presentation::BitmapFont small_font;
  presentation::BitmapFont large_font;
  assets::PccImage hud_bar;
  assets::SpriteSheet hud_sprites;
  int hud_cached_char = -1;
  assets::SpriteSheet hud_char_srb;
  engine::RgbaPalette hud_pal{};
  std::array<char, kTextBufSize> small_text{};
  std::array<char, kTextBufSize> large_text{};
  int hud_char = 0;
  int hud_flakes = kDefaultHudFlakes;
  int hud_score = kDefaultHudScore;
  int hud_hearts = presentation::kDefaultHudHalfHearts;
  int hud_lives = presentation::kDefaultHudLives;
  int hud_timer = presentation::kDefaultHudTimerSeconds;
  bool hud_key0 = true;
  bool hud_key1 = false;
  bool hud_key2 = false;
  PreviewTexture small_font_tex;
  PreviewTexture large_font_tex;
  PreviewTexture hud_tex;

  // Audio tab.
  int audio_index = 0;
  bool audio_dirty = true;
  bool audio_loop = true;
  bool audio_music_enabled = true;
  bool audio_sfx_enabled = true;
  assets::TfmxBank audio_bank;
  audio::TfmxSynthesizer audio_synth;
  AudioScope audio_scope;
  std::array<float, kScopeSamples> scope_left{};
  std::array<float, kScopeSamples> scope_right{};
  std::unique_ptr<platform::AudioOutput> audio_output;
  int pcm_offset = 0;
  int pcm_window = static_cast<int>(kPcmWindowDefault);
  std::vector<float> pcm_plot;

  explicit State(const InspectorConfig& config)
      : window(nullptr, &SDL_DestroyWindow),
        renderer(nullptr, &SDL_DestroyRenderer),
        pref_dir(config.pref_dir),
        open_file_dialog_requested(config.prompt_open_on_start),
        audio_synth(audio::kDefaultSampleRate) {
    audio_output = std::make_unique<platform::AudioOutput>(
      [this](std::span<std::int16_t> pcm) {
        audio_synth.RenderStereoS16(pcm);
        audio_scope.PushStereoS16(pcm);
      },
      audio_synth.SampleRate()
    );

    if (!config.data_dir.empty()) {
      const std::filesystem::path resolved =
        assets::FloppyArchive::ResolvePath(config.data_dir);
      archive.emplace(assets::FloppyArchive::LoadFromFile(resolved));
      last_dialog_location = resolved.parent_path();
      PopulateIndex();
    }

    std::snprintf(small_text.data(), small_text.size(), "HALLO ÄÖÜß 123!");
    std::snprintf(large_text.data(), large_text.size(), "KELLOGG LAND 1994!");

    window.reset(SDL_CreateWindow(
      config.title.c_str(),
      config.window_width,
      config.window_height,
      SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY
    ));
    if (!window) {
      throw std::runtime_error(
        platform::SdlErrorMessage("Failed to create SDL window")
      );
    }

    renderer.reset(SDL_CreateRenderer(window.get(), nullptr));
    if (!renderer) {
      throw std::runtime_error(
        platform::SdlErrorMessage("Failed to create SDL renderer")
      );
    }

    (void)SDL_SetRenderVSync(renderer.get(), 1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.Fonts->AddFontDefaultVector();

    ImGuiStyle& style = ImGui::GetStyle();
    ImGui::StyleColorsDark();
    style.FontSizeBase = kUiFontSize;
    style.FrameRounding = kUiRounding;
    style.GrabRounding = kUiRounding;

    ImGui_ImplSDL3_InitForSDLRenderer(window.get(), renderer.get());
    ImGui_ImplSDLRenderer3_Init(renderer.get());
    imgui_initialized = true;
  }

  ~State() {
    audio_output.reset();
    pcc_tex.handle.reset();
    srb_tex.handle.reset();
    ico_tex.handle.reset();
    level_tex.handle.reset();
    small_font_tex.handle.reset();
    large_font_tex.handle.reset();
    hud_tex.handle.reset();
    if (imgui_initialized) {
      ImGui_ImplSDLRenderer3_Shutdown();
      ImGui_ImplSDL3_Shutdown();
      ImGui::DestroyContext();
    }
  }

  State(const State&) = delete;
  State& operator=(const State&) = delete;
  State(State&&) = delete;
  State& operator=(State&&) = delete;

  void PopulateIndex() {
    all_files = archive->ListNames();
    pcc_files.clear();
    srb_files.clear();
    ico_files.clear();
    level_stems.clear();
    for (const std::string& name : all_files) {
      if (name.ends_with(".PCC")) {
        pcc_files.push_back(name);
      } else if (name.ends_with(".SRB")) {
        srb_files.push_back(name);
      } else if (name.ends_with(".ICO")) {
        ico_files.push_back(name);
      } else if (name.ends_with(".MAP")) {
        const std::string stem = name.substr(0, name.size() - kExtensionLength);
        if (archive->Contains(stem + ".ARE")) {
          level_stems.push_back(stem);
        }
      }
    }

    level_index = level_stems.size() <= 1U ? 0 : 1;
  }

  void ResetTabState() {
    pcc_index = 0;
    pcc_stitched_title = false;
    pcc_dirty = true;
    srb_index = 0;
    srb_frame_index = 0;
    srb_sheet_dirty = true;
    srb_tex_dirty = true;
    ico_index = 0;
    ico_combined_bank = false;
    ico_dirty = true;
    level_data_dirty = true;
    level_render_dirty = true;
    fonts_loaded = false;
    fonts_dirty = true;
    hud_dirty = true;
    hud_cached_char = -1;
    audio_index = 0;
    audio_dirty = true;
  }

  bool TryLoadArchive(const std::filesystem::path& path, bool persist_path) {
    try {
      const std::filesystem::path resolved =
        assets::FloppyArchive::ResolvePath(path);
      archive.emplace(assets::FloppyArchive::LoadFromFile(resolved));
      PopulateIndex();
      ResetTabState();
      load_error.clear();
      last_dialog_location = resolved.parent_path();
      if (persist_path && !pref_dir.empty()) {
        (void)platform::SaveDataPath(pref_dir, resolved);
      }

      return true;
    } catch (const std::exception& error) {
      load_error = error.what();
      last_dialog_location = path.parent_path();
      return false;
    }
  }

  void PromptOpenArchive() {
    open_file_dialog_requested = false;
    constexpr std::array<platform::FileDialogFilter, 1> kFilters = {{
      {
        .name = "Kellogg's Land Floppy Archive (PCKELL.SET)",
        .pattern = "set",
      },
    }};
    const platform::FileDialogResult dialog = platform::ShowOpenFileDialog(
      {
        .title = "Select original PCKELL.SET",
        .filters = kFilters,
        .default_location = last_dialog_location,
      }
    );
    if (dialog.status == platform::FileDialogStatus::kSelected) {
      (void)TryLoadArchive(dialog.path, /*persist_path=*/true);
    } else if (
      dialog.status == platform::FileDialogStatus::kUnavailable &&
      !dialog.error.empty()
    ) {
      load_error = dialog.error;
    }
  }

  void JumpToAsset(const std::string& name) {
    auto find_in =
      [](const std::vector<std::string>& list, std::string_view key) -> int {
      for (std::size_t i = 0; i < list.size(); ++i) {
        if (list[i] == key) {
          return static_cast<int>(i);
        }
      }

      return -1;
    };

    if (name.ends_with(".PCC")) {
      const int idx = find_in(pcc_files, name);
      if (idx >= 0) {
        pcc_index = idx;
        pcc_stitched_title = false;
        pcc_dirty = true;
        requested_tab = InspectorTab::kPcc;
        has_tab_request = true;
      }
    } else if (name.ends_with(".SRB")) {
      const int idx = find_in(srb_files, name);
      if (idx >= 0) {
        srb_index = idx;
        srb_frame_index = 0;
        srb_sheet_dirty = true;
        srb_tex_dirty = true;
        requested_tab = InspectorTab::kSrb;
        has_tab_request = true;
      }
    } else if (name.ends_with(".ICO")) {
      const int idx = find_in(ico_files, name);
      if (idx >= 0) {
        ico_index = idx;
        ico_combined_bank = false;
        ico_dirty = true;
        requested_tab = InspectorTab::kIco;
        has_tab_request = true;
      }
    } else if (name.ends_with(".MAP") || name.ends_with(".ARE")) {
      const std::string stem = name.substr(0, name.size() - kExtensionLength);
      const int idx = find_in(level_stems, stem);
      if (idx >= 0) {
        level_index = idx;
        level_data_dirty = true;
        level_render_dirty = true;
        requested_tab = InspectorTab::kLevel;
        has_tab_request = true;
      }
    } else if (name.ends_with(".TFX") || name.ends_with(".SAM")) {
      const std::string stem = name.substr(0, name.size() - kExtensionLength);
      for (std::size_t i = 0; i < audio::kAudioBankCount; ++i) {
        const auto bank_id = static_cast<audio::AudioBankId>(i);
        if (stem == audio::AudioSpec(bank_id).stem) {
          audio_index = static_cast<int>(i);
          audio_dirty = true;
          requested_tab = InspectorTab::kAudio;
          has_tab_request = true;
          break;
        }
      }
    }
  }

  ImGuiTabItemFlags TabFlags(InspectorTab tab) {
    if (has_tab_request && requested_tab == tab) {
      has_tab_request = false;
      return ImGuiTabItemFlags_SetSelected;
    }

    return ImGuiTabItemFlags_None;
  }

  void RebuildPccTexture() {
    if (!archive || pcc_files.empty()) {
      return;
    }

    auto load_title = [&]() {
      const std::array<assets::PccImage, assets::kPccQuadrantCount> quadrants{
        archive->Decode("KELL256A.PCC", assets::DecodePcc),
        archive->Decode("KELL256B.PCC", assets::DecodePcc),
        archive->Decode("KELL256C.PCC", assets::DecodePcc),
        archive->Decode("KELL256D.PCC", assets::DecodePcc),
      };
      return assets::StitchPccQuadrants(quadrants);
    };
    const assets::PccImage img =
      pcc_stitched_title
        ? load_title()
        : assets::DecodePcc(
            archive->Require(pcc_files[static_cast<std::size_t>(pcc_index)])
          );
    engine::Framebuffer fb(img.width, img.height);
    engine::Blitter blitter(fb);
    blitter.BlitOpaque(presentation::AsSurface(img), 0, 0);
    pcc_pal6 = img.palette6;
    pcc_pal8 = presentation::ToRgbaPalette(img.palette);
    pcc_tex.Upload(renderer.get(), fb, pcc_pal8);
    pcc_dirty = false;
  }

  void RebuildSrbTexture() {
    if (!archive || srb_files.empty()) {
      return;
    }

    if (srb_sheet_dirty) {
      srb_sheet = assets::DecodeSrb(
        archive->Require(srb_files[static_cast<std::size_t>(srb_index)])
      );
      srb_frame_index = 0;
      srb_sheet_dirty = false;
    }

    if (srb_sheet.Frames().empty()) {
      srb_tex_dirty = false;
      return;
    }

    srb_frame_index = std::clamp(
      srb_frame_index,
      0,
      static_cast<int>(srb_sheet.Frames().size()) - 1
    );
    const auto& frame =
      srb_sheet.Frames()[static_cast<std::size_t>(srb_frame_index)];
    const auto pal = presentation::ToRgbaPalette(
      assets::LoadWorldGameplayPalette(
        *archive,
        static_cast<assets::WorldId>(srb_world),
        static_cast<assets::CharacterId>(srb_char)
      )
    );

    const int w = static_cast<int>(frame.width);
    const int h = static_cast<int>(frame.height);
    engine::Framebuffer fb(w, h);
    engine::Blitter blitter(fb);
    presentation::DrawSprite(
      blitter,
      frame,
      static_cast<int>(frame.origin_x),
      static_cast<int>(frame.origin_y),
      {
        .water_screen_y = srb_underwater ? presentation::kFullyUnderwater
                                         : presentation::kNoWaterLine,
        .white_flash = srb_white_flash,
      }
    );

    srb_tex
      .Upload(renderer.get(), fb, pal, [&frame](std::span<std::uint32_t> rgba) {
        for (std::size_t i = 0; i < frame.pixels.size(); ++i) {
          if (frame.pixels[i] == assets::kTransparentPixel) {
            rgba[i] = 0U;
          }
        }
      });
    srb_tex_dirty = false;
  }

  void RebuildIcoTexture() {
    if (!archive || ico_files.empty()) {
      return;
    }

    const auto world = static_cast<assets::WorldId>(ico_world);
    const auto character = static_cast<assets::CharacterId>(ico_char);
    const auto pal = presentation::ToRgbaPalette(
      assets::LoadWorldGameplayPalette(*archive, world, character)
    );

    std::vector<assets::Tile> tiles;
    std::vector<bool> present;
    if (ico_combined_bank) {
      const auto bank = assets::LoadTileBankForLevel(
        *archive,
        world,
        character,
        ico_include_boss_snake
      );
      tiles.resize(assets::TileBank::kSlotCount);
      present.resize(assets::TileBank::kSlotCount, false);
      for (std::size_t slot = 0; slot < assets::TileBank::kSlotCount; ++slot) {
        if (const assets::Tile* tile = bank.At(slot); tile != nullptr) {
          tiles[slot] = *tile;
          present[slot] = true;
        }
      }
    } else {
      tiles = assets::DecodeIco(
        archive->Require(ico_files[static_cast<std::size_t>(ico_index)])
      );
      present.assign(tiles.size(), true);
    }

    ico_tile_count = static_cast<int>(tiles.size());
    if (ico_tile_count <= 0) {
      ico_dirty = false;
      return;
    }

    const int rows = (ico_tile_count + kTileSheetCols - 1) / kTileSheetCols;
    const int sheet_w = kTileSheetCols * assets::kTilePx;
    const int sheet_h = rows * assets::kTilePx;

    engine::Framebuffer fb(sheet_w, sheet_h);
    engine::Blitter blitter(fb);
    const std::uint8_t mask = ico_underwater
                                ? presentation::kKeepAllIndexBits
                                : presentation::kAboveWaterIndexMask;
    for (int t = 0; t < ico_tile_count; ++t) {
      if (!present[static_cast<std::size_t>(t)]) {
        continue;
      }

      const int tx0 = (t % kTileSheetCols) * assets::kTilePx;
      const int ty0 = (t / kTileSheetCols) * assets::kTilePx;
      const engine::SurfaceView src =
        presentation::AsSurface(tiles[static_cast<std::size_t>(t)]);
      blitter.BlitOpaqueMasked(src, src.Bounds(), tx0, ty0, mask, 0);
    }

    ico_tex.Upload(renderer.get(), fb, pal, [&](std::span<std::uint32_t> rgba) {
      for (int t = 0; t < rows * kTileSheetCols; ++t) {
        if (t < ico_tile_count && present[static_cast<std::size_t>(t)]) {
          continue;
        }

        const int tx0 = (t % kTileSheetCols) * assets::kTilePx;
        const int ty0 = (t / kTileSheetCols) * assets::kTilePx;
        for (int y = 0; y < assets::kTilePx; ++y) {
          const std::size_t dst_row = static_cast<std::size_t>(ty0 + y) *
                                        static_cast<std::size_t>(sheet_w) +
                                      static_cast<std::size_t>(tx0);
          std::fill_n(
            rgba.begin() + static_cast<std::ptrdiff_t>(dst_row),
            assets::kTilePx,
            0U
          );
        }
      }
    });
    ico_dirty = false;
  }

  void RebuildLevelData() {
    if (!archive || level_stems.empty()) {
      return;
    }

    const std::string& stem =
      level_stems[static_cast<std::size_t>(level_index)];
    const auto character = static_cast<assets::CharacterId>(level_char);
    assets::LevelAssets loaded = assets::LoadLevel(*archive, stem, character);
    level_map = std::move(loaded.map);
    level_area = std::move(loaded.area);
    level_bank = std::move(loaded.tiles);
    level_pal = presentation::ToRgbaPalette(loaded.palette);

    const int max_cam_x = std::max(
      0,
      static_cast<int>(level_map.width) * assets::kTilePx - level_view_w
    );
    const int max_cam_y = std::max(
      0,
      static_cast<int>(level_map.height) * assets::kTilePx - level_view_h
    );
    const int spawn_x = static_cast<int>(level_area.spawns[0].WorldX());
    const int spawn_y = static_cast<int>(level_area.spawns[0].WorldY());
    level_cam_x =
      std::clamp(spawn_x - (level_view_w / kHalfDivisor), 0, max_cam_x);
    level_cam_y =
      std::clamp(spawn_y - (level_view_h / kHalfDivisor), 0, max_cam_y);

    level_data_dirty = false;
    level_render_dirty = true;
  }

  void RebuildLevelTexture() {
    if (level_data_dirty) {
      RebuildLevelData();
    }

    if (level_fb.Width() != level_view_w || level_fb.Height() != level_view_h) {
      level_fb.Resize(level_view_w, level_view_h);
    }

    engine::Blitter blitter(level_fb);
    presentation::DrawTileMap(
      blitter,
      level_map,
      level_bank,
      {.x = level_cam_x, .y = level_cam_y},
      level_area.WaterLine()
    );
    level_tex.Upload(renderer.get(), level_fb, level_pal);
    level_render_dirty = false;
  }

  void EnsureFontsLoaded() {
    if (fonts_loaded || !archive) {
      return;
    }

    small_font = presentation::MakeSmallFont(
      archive->Decode("FON_1.PCC", assets::DecodePcc),
      archive->Decode("FON_1B.PCC", assets::DecodePcc)
    );
    large_font = presentation::MakeLargeFont(
      archive->Decode("FON_2.PCC", assets::DecodePcc)
    );
    hud_bar = archive->Decode("GAMEBAR.PCC", assets::DecodePcc);
    hud_sprites = archive->Decode("GAMEBAR.SRB", assets::DecodeSrb);
    fonts_loaded = true;
  }

  void RebuildFontTexture() {
    EnsureFontsLoaded();
    if (!fonts_loaded) {
      return;
    }

    {
      engine::Framebuffer fb(kFontPreviewW, kSmallFontPreviewH);
      fb.Clear(0);
      engine::Blitter blitter(fb);
      presentation::DrawText(
        blitter,
        small_font,
        kFontPaddingX,
        kSmallFontPreviewY,
        small_text.data()
      );
      const auto pal = presentation::ToRgbaPalette(small_font.Palette());
      small_font_tex.Upload(renderer.get(), fb, pal);
    }

    {
      engine::Framebuffer fb(kFontPreviewW, kLargeFontPreviewH);
      fb.Clear(0);
      engine::Blitter blitter(fb);
      presentation::DrawText(
        blitter,
        large_font,
        kFontCenterX,
        kLargeFontPreviewY,
        large_text.data(),
        {.align = presentation::TextAlign::kCenter}
      );
      const auto pal = presentation::ToRgbaPalette(large_font.Palette());
      large_font_tex.Upload(renderer.get(), fb, pal);
    }

    fonts_dirty = false;
  }

  void RebuildHudTexture() {
    EnsureFontsLoaded();
    if (!fonts_loaded || !archive) {
      return;
    }

    if (hud_cached_char != hud_char) {
      const auto character = static_cast<assets::CharacterId>(hud_char);
      hud_char_srb = archive->Decode(
        assets::CharacterSpec(character).srb_file,
        assets::DecodeSrb
      );
      hud_pal = presentation::ToRgbaPalette(
        assets::LoadWorldGameplayPalette(
          *archive,
          assets::WorldId::kWorld1,
          character
        )
      );
      hud_cached_char = hud_char;
    }

    const std::uint8_t keys = static_cast<std::uint8_t>(hud_key0 ? 1U : 0U) |
                              static_cast<std::uint8_t>(hud_key1 ? 2U : 0U) |
                              static_cast<std::uint8_t>(hud_key2 ? 4U : 0U);
    const presentation::HudState hud{
      .flakes = hud_flakes,
      .keys_mask = keys,
      .score = static_cast<std::uint32_t>(std::max(0, hud_score)),
      .health_half_hearts = hud_hearts,
      .lives = hud_lives,
      .timer_seconds = hud_timer,
    };

    engine::Framebuffer fb(engine::kLogicalWidth, presentation::kHudHeight);
    engine::Blitter blitter(fb);
    presentation::DrawHudBar(
      blitter,
      hud_bar,
      hud_sprites,
      hud_char_srb,
      hud,
      0
    );
    hud_tex.Upload(renderer.get(), fb, hud_pal);
    hud_dirty = false;
  }

  void RebuildAudioBank() {
    if (!archive) {
      return;
    }

    const auto bank_id = static_cast<audio::AudioBankId>(audio_index);
    audio_bank = audio::LoadAudioBank(*archive, bank_id);
    audio_synth.LoadMusicBank(audio_bank);
    audio_synth.LoadSfxBank(audio_bank);
    pcm_offset = 0;
    audio_dirty = false;
  }

  void DrawArchiveTab() {
    ImGui::Text("PCKELL.SET / PCKELL.PRE — %zu files", all_files.size());
    ImGui::SameLine();
    if (ImGui::SmallButton("Open PCKELL.SET...")) {
      open_file_dialog_requested = true;
    }

    if (!load_error.empty()) {
      ImGui::TextColored(kColorErrorText, "%s", load_error.c_str());
    }

    ImGui::Separator();

    ImGui::SetNextItemWidth(kLeftPaneWidth);
    ImGui::Combo(
      "Type",
      &archive_filter,
      kArchiveFilterLabels.data(),
      kArchiveFilterCount
    );
    ImGui::SameLine();
    ImGui::SetNextItemWidth(kLeftPaneWidth);
    ImGui::InputText("Search", archive_search.data(), archive_search.size());

    const std::string_view needle(archive_search.data());
    constexpr ImGuiTableFlags kTableFlags =
      ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY;
    if (ImGui::BeginTable("archive_files", kArchiveTableCols, kTableFlags)) {
      ImGui::TableSetupScrollFreeze(0, 1);
      ImGui::TableSetupColumn("Filename");
      ImGui::TableSetupColumn("Bytes", ImGuiTableColumnFlags_WidthFixed);
      ImGui::TableSetupColumn("Action", ImGuiTableColumnFlags_WidthFixed);
      ImGui::TableHeadersRow();

      for (const std::string& name : all_files) {
        bool matches_type = true;
        switch (archive_filter) {
          case kArchiveFilterPcc:
            matches_type = name.ends_with(".PCC");
            break;
          case kArchiveFilterSrb:
            matches_type = name.ends_with(".SRB");
            break;
          case kArchiveFilterIco:
            matches_type = name.ends_with(".ICO");
            break;
          case kArchiveFilterMap:
            matches_type = name.ends_with(".MAP");
            break;
          case kArchiveFilterAre:
            matches_type = name.ends_with(".ARE");
            break;
          case kArchiveFilterAudio:
            matches_type = name.ends_with(".TFX") || name.ends_with(".SAM");
            break;
          default:
            break;
        }

        if (!matches_type || !ContainsCaseInsensitive(name, needle)) {
          continue;
        }

        const auto bytes = archive->Require(name);
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(name.c_str());
        ImGui::TableNextColumn();
        ImGui::Text("%zu", bytes.size());
        ImGui::TableNextColumn();
        ImGui::PushID(name.c_str());
        if (ImGui::SmallButton("Inspect")) {
          JumpToAsset(name);
        }

        ImGui::PopID();
      }

      ImGui::EndTable();
    }
  }

  void DrawPccTab() {
    if (pcc_files.empty()) {
      ImGui::TextUnformatted("No .PCC files loaded.");
      return;
    }

    ImGui::BeginChild(
      "pcc_list",
      ImVec2(kLeftPaneWidth, 0.0F),
      ImGuiChildFlags_Borders
    );
    const bool list_focused = ImGui::IsWindowFocused();
    if (
      SelectableOnClickOrFocus(
        "Title 320x480 (KELL256A..D)",
        pcc_stitched_title,
        list_focused
      )
    ) {
      pcc_stitched_title = true;
      pcc_dirty = true;
    }

    ImGui::Separator();
    for (int i = 0; i < static_cast<int>(pcc_files.size()); ++i) {
      const bool selected = !pcc_stitched_title && pcc_index == i;
      if (
        SelectableOnClickOrFocus(
          pcc_files[static_cast<std::size_t>(i)].c_str(),
          selected,
          list_focused
        )
      ) {
        pcc_index = i;
        pcc_stitched_title = false;
        pcc_dirty = true;
      }
    }

    ImGui::EndChild();

    ImGui::SameLine();
    ImGui::BeginChild(
      "pcc_preview",
      ImVec2(0.0F, 0.0F),
      ImGuiChildFlags_None,
      ImGuiWindowFlags_HorizontalScrollbar
    );
    if (pcc_dirty) {
      RebuildPccTexture();
    }

    ImGui::SliderInt("Zoom", &pcc_zoom, 1, kMaxZoomPcc);
    ImGui::Text(
      "%s (%dx%d)",
      pcc_stitched_title
        ? "KELL256A..D (Stitched)"
        : pcc_files[static_cast<std::size_t>(pcc_index)].c_str(),
      pcc_tex.width,
      pcc_tex.height
    );
    if (pcc_tex.handle) {
      DrawPixelArtImage(
        pcc_tex.handle.get(),
        ImVec2(
          static_cast<float>(pcc_tex.width * pcc_zoom),
          static_cast<float>(pcc_tex.height * pcc_zoom)
        )
      );
    }

    ImGui::Separator();
    if (
      ImGui::CollapsingHeader("256-Color VGA Palette (hover for VGA6 / RGB8)")
    ) {
      DrawPaletteGrid(pcc_pal6, pcc_pal8);
    }

    ImGui::EndChild();
  }

  void DrawSrbTab() {
    if (srb_files.empty()) {
      ImGui::TextUnformatted("No .SRB files loaded.");
      return;
    }

    ImGui::BeginChild(
      "srb_list",
      ImVec2(kLeftPaneWidth, 0.0F),
      ImGuiChildFlags_Borders
    );
    const bool list_focused = ImGui::IsWindowFocused();
    for (int i = 0; i < static_cast<int>(srb_files.size()); ++i) {
      if (
        SelectableOnClickOrFocus(
          srb_files[static_cast<std::size_t>(i)].c_str(),
          srb_index == i,
          list_focused
        )
      ) {
        srb_index = i;
        srb_sheet_dirty = true;
        srb_tex_dirty = true;
      }
    }

    ImGui::EndChild();

    ImGui::SameLine();
    ImGui::BeginChild(
      "srb_preview",
      ImVec2(0.0F, 0.0F),
      ImGuiChildFlags_None,
      ImGuiWindowFlags_HorizontalScrollbar
    );
    if (srb_sheet_dirty || srb_tex_dirty) {
      RebuildSrbTexture();
    }

    const auto world_labels = WorldLabels();
    const auto char_labels = CharacterLabels();
    int world_idx = srb_world - kMinWorld;
    if (
      ImGui::Combo("World Palette", &world_idx, world_labels.data(), kMaxWorld)
    ) {
      srb_world = world_idx + kMinWorld;
      srb_tex_dirty = true;
    }

    if (
      ImGui::Combo(
        "Character Palette",
        &srb_char,
        char_labels.data(),
        kCharacterCount
      )
    ) {
      srb_tex_dirty = true;
    }

    if (!srb_sheet.Frames().empty()) {
      const int max_frame = static_cast<int>(srb_sheet.Frames().size()) - 1;
      if (ImGui::SliderInt("Frame", &srb_frame_index, 0, max_frame)) {
        srb_tex_dirty = true;
      }

      if (ImGui::Checkbox("Underwater Tint", &srb_underwater)) {
        srb_tex_dirty = true;
      }

      ImGui::SameLine();
      if (ImGui::Checkbox("White Hit Flash", &srb_white_flash)) {
        srb_tex_dirty = true;
      }

      ImGui::SameLine();
      ImGui::Checkbox("Hotspot Crosshair", &srb_show_hotspot);
      ImGui::SliderInt("Zoom", &srb_zoom, 1, kMaxZoomSrb);

      if (srb_tex_dirty) {
        RebuildSrbTexture();
      }

      const auto& frame =
        srb_sheet.Frames()[static_cast<std::size_t>(srb_frame_index)];
      const bool is_mirror =
        frame.id >= assets::kMirrorIdOffset &&
        srb_sheet.Find(
          static_cast<std::uint16_t>(frame.id - assets::kMirrorIdOffset)
        ) != nullptr;
      ImGui::Text(
        "ID: %u (0x%03X)%s | Size: %ux%u | Hotspot: (%u, %u)",
        static_cast<unsigned>(frame.id),
        static_cast<unsigned>(frame.id),
        is_mirror ? " [mirrored +50]" : "",
        static_cast<unsigned>(frame.width),
        static_cast<unsigned>(frame.height),
        static_cast<unsigned>(frame.origin_x),
        static_cast<unsigned>(frame.origin_y)
      );

      if (srb_tex.handle) {
        const ImVec2 pos = ImGui::GetCursorScreenPos();
        const float img_w = static_cast<float>(srb_tex.width * srb_zoom);
        const float img_h = static_cast<float>(srb_tex.height * srb_zoom);
        DrawCheckerboard(ImGui::GetWindowDrawList(), pos, img_w, img_h);
        DrawPixelArtImage(srb_tex.handle.get(), ImVec2(img_w, img_h));

        if (srb_show_hotspot) {
          ImDrawList* dl = ImGui::GetWindowDrawList();
          const float hx = pos.x + static_cast<float>(frame.origin_x) *
                                     static_cast<float>(srb_zoom);
          const float hy = pos.y + static_cast<float>(frame.origin_y) *
                                     static_cast<float>(srb_zoom);
          dl->AddLine(
            ImVec2(hx, pos.y),
            ImVec2(hx, pos.y + img_h),
            kColorCrosshair,
            kCrosshairThickness
          );
          dl->AddLine(
            ImVec2(pos.x, hy),
            ImVec2(pos.x + img_w, hy),
            kColorCrosshair,
            kCrosshairThickness
          );
        }
      }
    }

    ImGui::EndChild();
  }

  void DrawIcoTab() {
    if (ico_files.empty()) {
      ImGui::TextUnformatted("No .ICO files loaded.");
      return;
    }

    ImGui::BeginChild(
      "ico_list",
      ImVec2(kLeftPaneWidth, 0.0F),
      ImGuiChildFlags_Borders
    );
    const bool list_focused = ImGui::IsWindowFocused();
    if (ImGui::Checkbox("500-Slot Tile Bank", &ico_combined_bank)) {
      ico_dirty = true;
    }

    ImGui::Separator();
    for (int i = 0; i < static_cast<int>(ico_files.size()); ++i) {
      const bool selected = !ico_combined_bank && ico_index == i;
      if (
        SelectableOnClickOrFocus(
          ico_files[static_cast<std::size_t>(i)].c_str(),
          selected,
          list_focused
        )
      ) {
        ico_index = i;
        ico_combined_bank = false;
        ico_dirty = true;
      }
    }

    ImGui::EndChild();

    ImGui::SameLine();
    ImGui::BeginChild(
      "ico_preview",
      ImVec2(0.0F, 0.0F),
      ImGuiChildFlags_None,
      ImGuiWindowFlags_HorizontalScrollbar
    );
    const auto world_labels = WorldLabels();
    const auto char_labels = CharacterLabels();
    int world_idx = ico_world - kMinWorld;
    if (
      ImGui::Combo("World Palette", &world_idx, world_labels.data(), kMaxWorld)
    ) {
      ico_world = world_idx + kMinWorld;
      ico_dirty = true;
    }

    if (
      ImGui::Combo(
        "Character Palette",
        &ico_char,
        char_labels.data(),
        kCharacterCount
      )
    ) {
      ico_dirty = true;
    }

    if (
      ico_combined_bank &&
      ImGui::Checkbox("Include W2SNAKE Boss Tiles", &ico_include_boss_snake)
    ) {
      ico_dirty = true;
    }

    if (ImGui::Checkbox("Underwater Tint", &ico_underwater)) {
      ico_dirty = true;
    }

    ImGui::SliderInt("Zoom", &ico_zoom, 1, kMaxZoomIco);

    if (ico_dirty) {
      RebuildIcoTexture();
    }

    ImGui::Text("Tiles: %d", ico_tile_count);
    if (ico_tex.handle) {
      const ImVec2 pos = ImGui::GetCursorScreenPos();
      const float img_w = static_cast<float>(ico_tex.width * ico_zoom);
      const float img_h = static_cast<float>(ico_tex.height * ico_zoom);
      DrawPixelArtImage(ico_tex.handle.get(), ImVec2(img_w, img_h));
      if (ImGui::IsItemHovered()) {
        const ImVec2 mouse = ImGui::GetMousePos();
        const int col =
          static_cast<int>(mouse.x - pos.x) / (assets::kTilePx * ico_zoom);
        const int row =
          static_cast<int>(mouse.y - pos.y) / (assets::kTilePx * ico_zoom);
        const int tile_idx = row * kTileSheetCols + col;
        if (
          col >= 0 && col < kTileSheetCols && tile_idx >= 0 &&
          tile_idx < ico_tile_count
        ) {
          ImGui::BeginTooltip();
          ImGui::Text("Tile %d (0x%03X)", tile_idx, tile_idx);
          ImGui::EndTooltip();
        }
      }
    }

    ImGui::EndChild();
  }

  void DrawLevelTab() {
    if (level_stems.empty()) {
      ImGui::TextUnformatted("No .MAP/.ARE levels loaded.");
      return;
    }

    if (level_data_dirty) {
      RebuildLevelData();
    }

    ImGui::SetNextItemWidth(kLeftPaneWidth);
    if (
      ImGui::BeginCombo(
        "Level",
        level_stems[static_cast<std::size_t>(level_index)].c_str()
      )
    ) {
      for (int i = 0; i < static_cast<int>(level_stems.size()); ++i) {
        if (
          ImGui::Selectable(
            level_stems[static_cast<std::size_t>(i)].c_str(),
            level_index == i
          )
        ) {
          level_index = i;
          level_data_dirty = true;
        }
      }

      ImGui::EndCombo();
    }

    ImGui::SameLine();
    ImGui::SetNextItemWidth(kLeftPaneWidth);
    const auto level_char_labels = CharacterLabels();
    if (
      ImGui::Combo(
        "Character",
        &level_char,
        level_char_labels.data(),
        kCharacterCount
      )
    ) {
      level_data_dirty = true;
    }

    if (level_data_dirty) {
      RebuildLevelData();
    }

    const int map_px_w = static_cast<int>(level_map.width) * assets::kTilePx;
    const int map_px_h = static_cast<int>(level_map.height) * assets::kTilePx;
    const int max_cam_x = std::max(0, map_px_w - level_view_w);
    const int max_cam_y = std::max(0, map_px_h - level_view_h);
    level_cam_x = std::clamp(level_cam_x, 0, max_cam_x);
    level_cam_y = std::clamp(level_cam_y, 0, max_cam_y);
    if (ImGui::SliderInt("Cam X", &level_cam_x, 0, max_cam_x)) {
      level_render_dirty = true;
    }

    if (ImGui::SliderInt("Cam Y", &level_cam_y, 0, max_cam_y)) {
      level_render_dirty = true;
    }

    if (ImGui::SliderInt("Zoom", &level_zoom, 1, kMaxZoomLevel)) {
      level_render_dirty = true;
    }

    ImGui::Checkbox("Water", &ov_water);
    ImGui::SameLine();
    ImGui::Checkbox("Walls", &ov_walls);
    ImGui::SameLine();
    ImGui::Checkbox("Ceilings", &ov_ceilings);
    ImGui::SameLine();
    ImGui::Checkbox("Climb", &ov_climbable);
    ImGui::SameLine();
    ImGui::Checkbox("Turn", &ov_turnaround);
    ImGui::SameLine();
    ImGui::Checkbox("Meta", &ov_meta);
    ImGui::SameLine();
    ImGui::Checkbox("Spawns", &ov_spawns);
    ImGui::SameLine();
    ImGui::Checkbox("Entities", &ov_entities);

    ImGui::Text(
      "Map: %ux%u tiles | water_y: %u | vitamins: %u | collectibles: %u | "
      "entities: %zu (drag map to pan)",
      static_cast<unsigned>(level_map.width),
      static_cast<unsigned>(level_map.height),
      static_cast<unsigned>(level_area.water_y),
      static_cast<unsigned>(level_area.vitamin_count),
      static_cast<unsigned>(level_area.collectible_count),
      level_area.entities.size()
    );

    // Fit level canvas to remaining window space.
    const ImVec2 avail = ImGui::GetContentRegionAvail();
    const int desired_w = std::clamp(
      std::min(map_px_w, static_cast<int>(avail.x) / level_zoom),
      std::min(map_px_w, kMinLevelPreviewW),
      kMaxLevelPreviewDim
    );
    const int desired_h = std::clamp(
      std::min(map_px_h, static_cast<int>(avail.y) / level_zoom),
      std::min(map_px_h, kMinLevelPreviewH),
      kMaxLevelPreviewDim
    );
    if (
      desired_w > 0 && desired_h > 0 &&
      (desired_w != level_view_w || desired_h != level_view_h)
    ) {
      level_view_w = desired_w;
      level_view_h = desired_h;
      level_cam_x =
        std::clamp(level_cam_x, 0, std::max(0, map_px_w - level_view_w));
      level_cam_y =
        std::clamp(level_cam_y, 0, std::max(0, map_px_h - level_view_h));
      level_render_dirty = true;
    }

    if (level_render_dirty) {
      RebuildLevelTexture();
    }

    if (level_tex.handle) {
      const ImVec2 origin = ImGui::GetCursorScreenPos();
      const float zoom_f = static_cast<float>(level_zoom);
      const float img_w = static_cast<float>(level_view_w) * zoom_f;
      const float img_h = static_cast<float>(level_view_h) * zoom_f;
      DrawPixelArtImage(level_tex.handle.get(), ImVec2(img_w, img_h));
      ImGui::SetCursorScreenPos(origin);
      ImGui::InvisibleButton("##level_canvas", ImVec2(img_w, img_h));

      const bool image_hovered = ImGui::IsItemHovered();
      if (
        ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left)
      ) {
        const ImVec2 delta = ImGui::GetIO().MouseDelta;
        level_drag_rem_x += delta.x;
        level_drag_rem_y += delta.y;
        const int dx = static_cast<int>(level_drag_rem_x / zoom_f);
        const int dy = static_cast<int>(level_drag_rem_y / zoom_f);
        if (dx != 0 || dy != 0) {
          level_drag_rem_x -= static_cast<float>(dx) * zoom_f;
          level_drag_rem_y -= static_cast<float>(dy) * zoom_f;
          const int cur_max_x = std::max(0, map_px_w - level_view_w);
          const int cur_max_y = std::max(0, map_px_h - level_view_h);
          level_cam_x = std::clamp(level_cam_x - dx, 0, cur_max_x);
          level_cam_y = std::clamp(level_cam_y - dy, 0, cur_max_y);
          level_render_dirty = true;
        }
      } else {
        level_drag_rem_x = 0.0F;
        level_drag_rem_y = 0.0F;
      }

      ImDrawList* dl = ImGui::GetWindowDrawList();
      dl->PushClipRect(
        origin,
        ImVec2(origin.x + img_w, origin.y + img_h),
        true
      );

      if (
        const auto water_y = level_area.WaterLine();
        ov_water && water_y.has_value()
      ) {
        const int water_sy = *water_y - level_cam_y;
        if (water_sy >= 0 && water_sy < level_view_h) {
          const float y = origin.y + static_cast<float>(water_sy) * zoom_f;
          dl->AddLine(
            ImVec2(origin.x, y),
            ImVec2(origin.x + img_w, y),
            kColorWaterLine,
            kOverlayThickness
          );
        }
      }

      if (ov_walls || ov_ceilings || ov_climbable || ov_turnaround || ov_meta) {
        const int tx0 = std::max(0, level_cam_x / assets::kTilePx);
        const int ty0 = std::max(0, level_cam_y / assets::kTilePx);
        const int tx1 = std::min(
          static_cast<int>(level_map.width),
          (level_cam_x + level_view_w) / assets::kTilePx + 1
        );
        const int ty1 = std::min(
          static_cast<int>(level_map.height),
          (level_cam_y + level_view_h) / assets::kTilePx + 1
        );
        for (int ty = ty0; ty < ty1; ++ty) {
          for (int tx = tx0; tx < tx1; ++tx) {
            const std::uint16_t word = level_map.At(
              static_cast<std::uint16_t>(tx),
              static_cast<std::uint16_t>(ty)
            );
            const float sx =
              origin.x +
              static_cast<float>(tx * assets::kTilePx - level_cam_x) * zoom_f;
            const float sy =
              origin.y +
              static_cast<float>(ty * assets::kTilePx - level_cam_y) * zoom_f;
            const float side = static_cast<float>(assets::kTilePx) * zoom_f;
            if (ov_walls && (word & assets::kTileWallBit) != 0U) {
              dl->AddRect(
                ImVec2(sx, sy),
                ImVec2(sx + side, sy + side),
                kColorWall
              );
            }

            if (ov_ceilings && (word & assets::kTileCeilingBit) != 0U) {
              dl->AddRectFilled(
                ImVec2(sx, sy),
                ImVec2(sx + side, sy + kCeilingBarHeight),
                kColorCeiling
              );
            }

            if (ov_climbable && (word & assets::kTileClimbableBit) != 0U) {
              dl->AddRectFilled(
                ImVec2(sx, sy),
                ImVec2(sx + side, sy + side),
                kColorClimbable
              );
            }

            if (
              ov_turnaround && (word & assets::kTilePlatformTurnaroundBit) != 0U
            ) {
              dl->AddRect(
                ImVec2(sx + kTurnaroundInset, sy + kTurnaroundInset),
                ImVec2(
                  sx + side - kTurnaroundInset,
                  sy + side - kTurnaroundInset
                ),
                kColorTurnaround
              );
            }

            if (ov_meta && (word & assets::kTileMetaBit) != 0U) {
              dl->AddCircleFilled(
                ImVec2(sx + kTileHalf * zoom_f, sy + kTileHalf * zoom_f),
                kMetaDotRadius,
                kColorMeta
              );
            }
          }
        }
      }

      if (ov_spawns) {
        for (std::size_t i = 0; i < level_area.spawns.size(); ++i) {
          const auto& sp = level_area.spawns[i];
          if (sp.raw_x == 0 && sp.raw_y == 0 && i > 0) {
            continue;
          }

          const float sx =
            origin.x +
            static_cast<float>(static_cast<int>(sp.WorldX()) - level_cam_x) *
              zoom_f;
          const float sy =
            origin.y +
            static_cast<float>(static_cast<int>(sp.WorldY()) - level_cam_y) *
              zoom_f;
          dl->AddCircle(
            ImVec2(sx, sy),
            kSpawnMarkerRadius,
            kColorSpawn,
            0,
            kOverlayThickness
          );
        }
      }

      const ImVec2 mouse = ImGui::GetMousePos();
      const assets::AreaEntity* hovered_entity = nullptr;
      if (ov_entities) {
        for (const auto& ent : level_area.entities) {
          const float sx =
            origin.x +
            static_cast<float>(static_cast<int>(ent.x) - level_cam_x) * zoom_f;
          const float sy =
            origin.y +
            static_cast<float>(static_cast<int>(ent.y) - level_cam_y) * zoom_f;
          dl->AddRectFilled(
            ImVec2(sx - kEntityMarkerRadius, sy - kEntityMarkerRadius),
            ImVec2(sx + kEntityMarkerRadius, sy + kEntityMarkerRadius),
            kColorEntity
          );
          if (
            image_hovered && hovered_entity == nullptr &&
            std::abs(mouse.x - sx) <= kHoverDistThreshold &&
            std::abs(mouse.y - sy) <= kHoverDistThreshold
          ) {
            hovered_entity = &ent;
          }
        }
      }

      dl->PopClipRect();

      if (hovered_entity != nullptr) {
        ImGui::BeginTooltip();
        ImGui::Text(
          "Entity type: 0x%02X (%u)\nWorld pos: (%u, %u)",
          static_cast<unsigned>(hovered_entity->type_id),
          static_cast<unsigned>(hovered_entity->type_id),
          static_cast<unsigned>(hovered_entity->x),
          static_cast<unsigned>(hovered_entity->y)
        );
        ImGui::EndTooltip();
      }
    }
  }

  void DrawFontsHudTab() {
    ImGui::TextUnformatted("FON_1 / FON_1B (8x7) & FON_2 (16x15) Preview");
    if (
      ImGui::InputText(
        "Small Text (FON_1/1B)",
        small_text.data(),
        small_text.size()
      )
    ) {
      fonts_dirty = true;
    }

    if (
      ImGui::InputText(
        "Large Text (FON_2)",
        large_text.data(),
        large_text.size()
      )
    ) {
      fonts_dirty = true;
    }

    if (fonts_dirty) {
      RebuildFontTexture();
    }

    if (small_font_tex.handle) {
      ImGui::TextUnformatted("FON_1 / FON_1B:");
      DrawPixelArtImage(
        small_font_tex.handle.get(),
        ImVec2(
          static_cast<float>(small_font_tex.width * kFontZoom),
          static_cast<float>(small_font_tex.height * kFontZoom)
        )
      );
    }

    if (large_font_tex.handle) {
      ImGui::TextUnformatted("FON_2:");
      DrawPixelArtImage(
        large_font_tex.handle.get(),
        ImVec2(
          static_cast<float>(large_font_tex.width * kFontZoom),
          static_cast<float>(large_font_tex.height * kFontZoom)
        )
      );
    }

    ImGui::Separator();
    ImGui::TextUnformatted("GAMEBAR HUD Preview");
    const auto hud_char_labels = CharacterLabels();
    if (
      ImGui::Combo(
        "HUD Character",
        &hud_char,
        hud_char_labels.data(),
        kCharacterCount
      )
    ) {
      hud_dirty = true;
    }

    if (ImGui::SliderInt("Flakes", &hud_flakes, 0, kMaxFlakes)) {
      hud_dirty = true;
    }

    if (ImGui::SliderInt("Score", &hud_score, 0, kMaxScore)) {
      hud_dirty = true;
    }

    if (ImGui::SliderInt("Half-Hearts", &hud_hearts, 0, kMaxHalfHearts)) {
      hud_dirty = true;
    }

    if (ImGui::SliderInt("Lives", &hud_lives, 0, kMaxLives)) {
      hud_dirty = true;
    }

    if (ImGui::SliderInt("Timer (sec)", &hud_timer, 0, kMaxTimer)) {
      hud_dirty = true;
    }

    if (ImGui::Checkbox("Key 1", &hud_key0)) {
      hud_dirty = true;
    }

    ImGui::SameLine();
    if (ImGui::Checkbox("Key 2", &hud_key1)) {
      hud_dirty = true;
    }

    ImGui::SameLine();
    if (ImGui::Checkbox("Key 3", &hud_key2)) {
      hud_dirty = true;
    }

    if (hud_dirty) {
      RebuildHudTexture();
    }

    if (hud_tex.handle) {
      DrawPixelArtImage(
        hud_tex.handle.get(),
        ImVec2(
          static_cast<float>(hud_tex.width * kHudZoom),
          static_cast<float>(hud_tex.height * kHudZoom)
        )
      );
    }
  }

  void DrawAudioTab() {
    std::array<const char*, audio::kAudioBankCount> bank_labels{};
    for (std::size_t i = 0; i < audio::kAudioBankCount; ++i) {
      bank_labels[i] =
        audio::AudioSpec(static_cast<audio::AudioBankId>(i)).stem.data();
    }

    if (
      ImGui::Combo(
        "TFMX Bank",
        &audio_index,
        bank_labels.data(),
        static_cast<int>(bank_labels.size())
      )
    ) {
      audio_dirty = true;
    }

    if (audio_dirty) {
      RebuildAudioBank();
    }

    const auto bank_id = static_cast<audio::AudioBankId>(audio_index);
    if (audio_output && audio_output->IsOpen()) {
      ImGui::Text(
        "Audio: %d Hz stereo | Song bytes: %zu | Sample bytes: %zu | SFX: %zu",
        audio_output->SampleRate(),
        audio_bank.song_data.size(),
        audio_bank.sample_data.size(),
        audio_bank.sfx_entries.size()
      );
    } else {
      ImGui::Text(
        "Audio: unavailable | Song bytes: %zu | Sample bytes: %zu | SFX: %zu",
        audio_bank.song_data.size(),
        audio_bank.sample_data.size(),
        audio_bank.sfx_entries.size()
      );
    }

    ImGui::Text(
      "Offsets: tracksteps=0x%X, patterns=0x%X, macros=0x%X",
      audio_bank.trackstep_offset,
      audio_bank.pattern_table_offset,
      audio_bank.macro_table_offset
    );

    if (ImGui::Button("Stop Music")) {
      audio_synth.StopMusic();
    }

    ImGui::SameLine();
    if (ImGui::Button("Stop SFX")) {
      audio_synth.StopSfx();
    }

    ImGui::SameLine();
    if (ImGui::Checkbox("Loop", &audio_loop)) {
      audio_synth.SetMusicLoop(audio_loop);
    }

    ImGui::SameLine();
    if (ImGui::Checkbox("Music", &audio_music_enabled)) {
      audio_synth.SetMusicEnabled(audio_music_enabled);
    }

    ImGui::SameLine();
    if (ImGui::Checkbox("SFX", &audio_sfx_enabled)) {
      audio_synth.SetSfxEnabled(audio_sfx_enabled);
    }

    if (
      ImGui::CollapsingHeader(
        "Live Output Waveform",
        ImGuiTreeNodeFlags_DefaultOpen
      )
    ) {
      audio_scope.CopyLatest(scope_left, scope_right);
      ImGui::PlotLines(
        "##scope_l",
        scope_left.data(),
        static_cast<int>(scope_left.size()),
        0,
        "L",
        kScopeMinVal,
        kScopeMaxVal,
        ImVec2(-1.0F, kScopePlotHeight)
      );
      ImGui::PlotLines(
        "##scope_r",
        scope_right.data(),
        static_cast<int>(scope_right.size()),
        0,
        "R",
        kScopeMinVal,
        kScopeMaxVal,
        ImVec2(-1.0F, kScopePlotHeight)
      );
    }

    if (ImGui::CollapsingHeader("Subsongs", ImGuiTreeNodeFlags_DefaultOpen)) {
      constexpr ImGuiTableFlags kTableFlags =
        ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg;
      const int playing_subsong = audio_synth.CurrentSubsong();
      const bool music_playing = audio_synth.IsMusicPlaying();
      const auto subsong_count =
        static_cast<std::size_t>(std::max(0, audio_synth.SubsongCount()));

      if (ImGui::BeginTable("tfmx_subsongs", kSubsongTableCols, kTableFlags)) {
        ImGui::TableSetupColumn("Slot", ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableSetupColumn("Name");
        ImGui::TableSetupColumn("Start", ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableSetupColumn("End", ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableSetupColumn("Tempo", ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableSetupColumn("Playback", ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableHeadersRow();

        for (std::size_t i = 0; i < subsong_count; ++i) {
          const auto start = audio_bank.subsong_start[i];
          const auto end = audio_bank.subsong_end[i];
          const auto tempo = audio_bank.subsong_tempo[i];
          const bool is_active =
            music_playing && playing_subsong == static_cast<int>(i);
          const std::string_view label = audio::SubsongLabel(bank_id, i);

          ImGui::TableNextRow();
          ImGui::PushID(static_cast<int>(i));

          ImGui::TableNextColumn();
          ImGui::Text("%zu", i);

          ImGui::TableNextColumn();
          ImGui::TextUnformatted(label.data(), label.data() + label.size());

          ImGui::TableNextColumn();
          ImGui::Text("%u", static_cast<unsigned>(start));

          ImGui::TableNextColumn();
          ImGui::Text("%u", static_cast<unsigned>(end));

          ImGui::TableNextColumn();
          ImGui::Text("%u", static_cast<unsigned>(tempo));

          ImGui::TableNextColumn();
          if (ImGui::SmallButton(is_active ? "Stop" : "Play")) {
            if (is_active) {
              audio_synth.StopMusic();
            } else {
              audio_synth.PlaySubsong(static_cast<int>(i), audio_loop);
            }
          }

          ImGui::PopID();
        }

        ImGui::EndTable();
      }
    }

    if (
      !audio_bank.sfx_entries.empty() && ImGui::CollapsingHeader(
                                           "Embedded SFX Descriptors",
                                           ImGuiTreeNodeFlags_DefaultOpen
                                         )
    ) {
      constexpr ImGuiTableFlags kTableFlags =
        ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg;
      if (ImGui::BeginTable("tfmx_sfx", kSfxTableCols, kTableFlags)) {
        ImGui::TableSetupColumn("#", ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableSetupColumn("Event");
        ImGui::TableSetupColumn("Note", ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableSetupColumn("Macro", ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableSetupColumn("Vol", ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableSetupColumn("Ch", ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableSetupColumn("Detune", ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableSetupColumn("Prio", ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableSetupColumn("Dur", ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableSetupColumn("Playback", ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableHeadersRow();

        for (std::size_t i = 0; i < audio_bank.sfx_entries.size(); ++i) {
          const auto& sfx = audio_bank.sfx_entries[i];
          const std::string_view label = audio::SfxLabel(bank_id, i);
          ImGui::TableNextRow();
          ImGui::PushID(static_cast<int>(i));

          ImGui::TableNextColumn();
          ImGui::Text("%zu", i);

          ImGui::TableNextColumn();
          ImGui::TextUnformatted(label.data(), label.data() + label.size());

          ImGui::TableNextColumn();
          ImGui::Text("%u", static_cast<unsigned>(sfx.note));

          ImGui::TableNextColumn();
          ImGui::Text("%u", static_cast<unsigned>(sfx.macro));

          ImGui::TableNextColumn();
          ImGui::Text("%u", static_cast<unsigned>(sfx.volume));

          ImGui::TableNextColumn();
          ImGui::Text("%u", static_cast<unsigned>(sfx.channel));

          ImGui::TableNextColumn();
          ImGui::Text("%d", static_cast<int>(sfx.detune));

          ImGui::TableNextColumn();
          ImGui::Text("%u", static_cast<unsigned>(sfx.priority));

          ImGui::TableNextColumn();
          ImGui::Text("%u", static_cast<unsigned>(sfx.duration));

          ImGui::TableNextColumn();
          if (ImGui::SmallButton("Play")) {
            audio_synth.TriggerSfx(i);
          }

          ImGui::PopID();
        }

        ImGui::EndTable();
      }
    }

    if (
      !audio_bank.sample_data.empty() &&
      ImGui::CollapsingHeader("Raw .SAM Sample Bank")
    ) {
      const int total = static_cast<int>(audio_bank.sample_data.size());
      ImGui::SliderInt(
        "Window Size",
        &pcm_window,
        static_cast<int>(kPcmWindowMin),
        std::min(total, static_cast<int>(kPcmWindowMax))
      );
      const int max_offset = std::max(0, total - pcm_window);
      pcm_offset = std::clamp(pcm_offset, 0, max_offset);
      ImGui::SliderInt("Offset", &pcm_offset, 0, max_offset);

      const int count = std::min(pcm_window, total - pcm_offset);
      pcm_plot.resize(static_cast<std::size_t>(count));
      for (int i = 0; i < count; ++i) {
        pcm_plot[static_cast<std::size_t>(i)] = static_cast<float>(
          audio_bank.sample_data[static_cast<std::size_t>(pcm_offset + i)]
        );
      }

      ImGui::PlotLines(
        "##pcm_wave",
        pcm_plot.data(),
        count,
        0,
        nullptr,
        kPcmMinVal,
        kPcmMaxVal,
        ImVec2(-1.0F, kPcmPlotHeight)
      );
    }
  }

  void Render() {
    if ((SDL_GetWindowFlags(window.get()) & SDL_WINDOW_MINIMIZED) != 0U) {
      SDL_Delay(static_cast<std::uint32_t>(kEventWaitMs));
      return;
    }

    ImGui_ImplSDLRenderer3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();

    const ImGuiIO& io = ImGui::GetIO();
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    constexpr ImGuiWindowFlags kRootFlags =
      ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
      ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
      ImGuiWindowFlags_NoBringToFrontOnFocus;

    if (ImGui::Begin("##inspector_root", nullptr, kRootFlags)) {
      if (!archive) {
        ImGui::TextUnformatted(
          "No floppy archive loaded. Select PCKELL.SET or pass --data <dir>."
        );
        if (ImGui::Button("Open PCKELL.SET...")) {
          open_file_dialog_requested = true;
        }

        if (!load_error.empty()) {
          ImGui::Spacing();
          ImGui::TextColored(kColorErrorText, "%s", load_error.c_str());
        }
      } else if (ImGui::BeginTabBar("inspector_tabs")) {
        if (
          ImGui::BeginTabItem(
            "Archive",
            nullptr,
            TabFlags(InspectorTab::kArchive)
          )
        ) {
          DrawArchiveTab();
          ImGui::EndTabItem();
        }

        if (
          ImGui::BeginTabItem(".PCC", nullptr, TabFlags(InspectorTab::kPcc))
        ) {
          DrawPccTab();
          ImGui::EndTabItem();
        }

        if (
          ImGui::BeginTabItem(".SRB", nullptr, TabFlags(InspectorTab::kSrb))
        ) {
          DrawSrbTab();
          ImGui::EndTabItem();
        }

        if (
          ImGui::BeginTabItem(".ICO", nullptr, TabFlags(InspectorTab::kIco))
        ) {
          DrawIcoTab();
          ImGui::EndTabItem();
        }

        if (
          ImGui::BeginTabItem("Level", nullptr, TabFlags(InspectorTab::kLevel))
        ) {
          DrawLevelTab();
          ImGui::EndTabItem();
        }

        if (
          ImGui::BeginTabItem(
            "Fonts & HUD",
            nullptr,
            TabFlags(InspectorTab::kFontsHud)
          )
        ) {
          DrawFontsHudTab();
          ImGui::EndTabItem();
        }

        if (
          ImGui::BeginTabItem("Audio", nullptr, TabFlags(InspectorTab::kAudio))
        ) {
          DrawAudioTab();
          ImGui::EndTabItem();
        }

        ImGui::EndTabBar();
      }
    }

    ImGui::End();

    ImGui::Render();
    SDL_SetRenderScale(
      renderer.get(),
      io.DisplayFramebufferScale.x,
      io.DisplayFramebufferScale.y
    );
    SDL_SetRenderDrawColor(
      renderer.get(),
      kClearColor,
      kClearColor,
      kClearColor,
      kOpaqueAlpha
    );
    SDL_RenderClear(renderer.get());
    ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer.get());
    SDL_RenderPresent(renderer.get());
  }
};

AssetInspector::AssetInspector(InspectorConfig config)
    : state_(std::make_unique<State>(std::move(config))) {}

AssetInspector::~AssetInspector() = default;

void AssetInspector::Run() {
  while (Iterate()) {
  }
}

bool AssetInspector::Iterate() {
  if (!state_->running) {
    return false;
  }

  auto handle_event = [this](const SDL_Event& event) {
    ImGui_ImplSDL3_ProcessEvent(&event);
    if (
      event.type == SDL_EVENT_QUIT ||
      (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED &&
        event.window.windowID == SDL_GetWindowID(state_->window.get()))
    ) {
      state_->running = false;
      return;
    }

    if (
      event.type == SDL_EVENT_KEY_DOWN &&
      event.key.scancode == SDL_SCANCODE_ESCAPE &&
      !ImGui::GetIO().WantCaptureKeyboard
    ) {
      state_->running = false;
    }
  };

  SDL_Event event{};
  if (SDL_WaitEventTimeout(&event, kEventWaitMs)) {
    handle_event(event);
  }

  while (SDL_PollEvent(&event)) {
    handle_event(event);
  }

  if (!state_->running) {
    return false;
  }

  if (state_->open_file_dialog_requested) {
    state_->PromptOpenArchive();
  }

  state_->Render();
  return state_->running;
}

}  // namespace kellogg::tools
