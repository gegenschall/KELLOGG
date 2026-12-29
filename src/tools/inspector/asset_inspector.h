#ifndef KELLOGG_TOOLS_INSPECTOR_ASSET_INSPECTOR_H_
#define KELLOGG_TOOLS_INSPECTOR_ASSET_INSPECTOR_H_

#include <filesystem>
#include <memory>
#include <string>

namespace kellogg::tools {

inline constexpr int kInspectorWindowWidth = 1120;
inline constexpr int kInspectorWindowHeight = 760;

struct InspectorConfig {
  std::string title = "Kellogg's Land — Asset Inspector (Debug Tool)";
  int window_width = kInspectorWindowWidth;
  int window_height = kInspectorWindowHeight;
  std::filesystem::path data_dir;
  std::filesystem::path pref_dir;
  bool prompt_open_on_start = false;
};

class AssetInspector {
 public:
  explicit AssetInspector(InspectorConfig config);
  ~AssetInspector();

  AssetInspector(const AssetInspector&) = delete;
  AssetInspector& operator=(const AssetInspector&) = delete;
  AssetInspector(AssetInspector&&) = delete;
  AssetInspector& operator=(AssetInspector&&) = delete;

  void Run();
  bool Iterate();

 private:
  struct State;
  std::unique_ptr<State> state_;
};

}  // namespace kellogg::tools

#endif
