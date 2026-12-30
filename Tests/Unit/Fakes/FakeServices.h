#pragma once

#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>
#include "Core/ServiceLocator.h"
#include "Interfaces/IApplicationService.h"
#include "Interfaces/IAssetService.h"
#include "Interfaces/ISaveService.h"

namespace Elysium::Tests {

// Records load requests and never loads anything: components queue preloads in LoadXml, and
// a test only cares that they asked. A test that needs an asset loaded puts it in with Put.
class FakeAssetService : public Services::IAssetService {
   public:
    void Initialize() override {}
    void Shutdown() override {}
    void Update(float) override {}

    Future<IAsset*> ReloadAsset(IAsset*) override { return {}; }
    void FinalizeAssets() override {}
    bool IsAssetLoaded(Path path) const override { return assets_.count(path) > 0; }
    bool IsLoading() const override { return loading; }
    IAsset* GetAsset(Path path) override {
        auto it = assets_.find(path);
        return it == assets_.end() ? nullptr : it->second.get();
    }
    const std::unordered_map<Path, std::unique_ptr<IAsset>>& GetAllAssets() const override { return assets_; }

    void Put(std::unique_ptr<IAsset> asset) {
        Path path = asset->GetPath();
        assets_[path] = std::move(asset);
    }

    std::vector<std::string> requested;
    bool loading = false;  // what IsLoading reports

   protected:
    Future<IAsset*> LoadAssetRaw(Path path, std::function<std::unique_ptr<IAsset>(Path)>) override {
        requested.push_back(path.GetRelativePath());
        return {};
    }
    IAsset* LoadAssetNowRaw(Path path, std::function<std::unique_ptr<IAsset>(Path)>, bool) override {
        requested.push_back(path.GetRelativePath());
        return GetAsset(path);
    }

   private:
    std::unordered_map<Path, std::unique_ptr<IAsset>> assets_;
};

class FakeApplicationService : public Services::IApplicationService {
   public:
    void Initialize() override {}
    void Shutdown() override {}
    void Update(float) override {}

    const ApplicationConfig& GetConfig() const override { return config; }
    AppMode GetMode() const override { return AppMode::Play; }
    void SetMode(AppMode) override {}
    float GetTime() const override { return 0.0f; }
    bool ShouldClose() const override { return false; }
    void RequestClose() override {}
    void RequestOpenProject(const std::string&) override {}
    int GetWindowWidth() const override { return config.windowWidth; }
    int GetWindowHeight() const override { return config.windowHeight; }

    ApplicationConfig config;
};

// Keeps the save in memory.
class FakeSaveService : public Services::ISaveService {
   public:
    void Initialize() override {}
    void Shutdown() override {}
    void Update(float) override {}

    std::optional<std::string> Load() override { return text; }
    bool Store(const std::string& saved) override {
        if (!full)
            text = saved;
        return !full;
    }
    void SetAside() override {
        aside = text;
        text.reset();
    }

    std::optional<std::string> text;
    std::optional<std::string> aside;
    bool full = false;  // makes Store fail
};

// A ServiceLocator with the fakes Core code reaches for while loading.
struct FakeServices {
    ServiceLocator locator;
    FakeAssetService& assets;
    FakeApplicationService& application;

    FakeServices()
        : assets(locator.Register<FakeAssetService, Services::IAssetService>(std::make_unique<FakeAssetService>())),
          application(locator.Register<FakeApplicationService, Services::IApplicationService>(
              std::make_unique<FakeApplicationService>())) {}
};

}  // namespace Elysium::Tests
