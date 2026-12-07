// sf3tsoereborn - ReXGlue Recompiled Project
//
// Customize your app by overriding virtual hooks from rex::ReXApp.

#pragma once

#include <rex/app/title_app.h>

#include "icon.generated.h"
#include "version.generated.h"

const rex::ppc::PPCImage kPPCImageConfig{};

class Sf3tsoerebornApp : public rex::app::TitleApp {
 public:
  Sf3tsoerebornApp() : TitleApp("sf3tsoereborn", kPPCImageConfig) {}

  // Override virtual hooks for customization:
  // void OnPostInitLogging() override {}
  // void OnPostSetup() override {}
  // void OnLoadXexImage(std::string& xex_image) override {}
  // void OnPostLoadXexImage() override {}
  // void OnCreateDialogs(rex::ui::ImGuiDrawer* drawer) override {}
  // std::unique_ptr<rex::ui::ImGuiDialog> CreateAchievementsOverlay() override;
  // std::unique_ptr<rex::ui::AchievementNotificationDialog>
  // CreateAchievementNotificationDialog() override;
  // void OnShutdown() override {}
  // void OnConfigurePaths(rex::PathConfig& paths) override {}
};

