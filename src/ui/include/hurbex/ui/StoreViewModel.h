#pragma once

#include "hurbex/core/ports/ISystem.h"
#include "hurbex/core/ports/IStorage.h"
#include "hurbex/ui/StoreLinks.h"
#include "hurbex/ui/Translator.h"

#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Types.h>

#include <functional>
#include <string_view>
#include <vector>

namespace Rml {
class Context;
}

namespace hurbex {

struct StoreLinkRowVM {
    Rml::String name;
    Rml::String url;
};

struct StoreActions {
    std::function<void(std::function<void()>)> rescan;
};

class StoreViewModel {
public:
    StoreViewModel(IStorage& storage, ISystem& system, const Translator& translator, StoreActions actions);

    bool bind(Rml::Context& context);
    void refresh();

private:
    void onNameChanged(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onUrlChanged(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onOpenOfficial(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onOpenCustom(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onAdd(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onRemove(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onRescan(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void setStatus(std::string key);
    bool save(std::vector<StoreLink> links);
    void open(std::string_view url);

    IStorage& storage_;
    ISystem& system_;
    const Translator& translator_;
    StoreActions actions_;
    Rml::DataModelHandle model_;
    std::vector<StoreLinkRowVM> officialSites_;
    std::vector<StoreLinkRowVM> customSites_;
    Rml::String name_;
    Rml::String url_;
    Rml::String status_;
    bool customSitesWritable_ = true;
};

} // namespace hurbex
