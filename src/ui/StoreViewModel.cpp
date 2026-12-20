#include "hurbex/ui/StoreViewModel.h"

#include "hurbex/ui/StoreLinks.h"

#include <RmlUi/Core/Context.h>

#include <algorithm>
#include <array>
#include <utility>

namespace hurbex {
namespace {

constexpr std::string_view kCustomSitesSetting = "store.custom_sites";

struct OfficialSite {
    const char* platform;
    const char* url;
};

constexpr std::array kOfficialSites = {
    OfficialSite{"steam", "https://store.steampowered.com/"},
    OfficialSite{"epic", "https://store.epicgames.com/"},
    OfficialSite{"gog", "https://www.gog.com/"},
    OfficialSite{"ubisoft", "https://store.ubisoft.com/"},
    OfficialSite{"ea", "https://www.ea.com/ea-play"},
    OfficialSite{"battlenet", "https://shop.battle.net/"},
    OfficialSite{"xbox", "https://www.xbox.com/games/store/"},
    OfficialSite{"riot", "https://www.riotgames.com/"},
    OfficialSite{"hoyoplay", "https://www.hoyoplay.com/"},
    OfficialSite{"rockstar", "https://store.rockstargames.com/"},
};

std::vector<StoreLinkRowVM> rows(const std::vector<StoreLink>& links) {
    std::vector<StoreLinkRowVM> result;
    result.reserve(links.size());
    for (const auto& link : links) {
        result.push_back({link.name, link.url});
    }
    return result;
}

} // namespace

StoreViewModel::StoreViewModel(IStorage& storage, ISystem& system, const Translator& translator, StoreActions actions)
    : storage_(storage), system_(system), translator_(translator), actions_(std::move(actions)) {
    officialSites_.reserve(kOfficialSites.size());
    for (const auto& site : kOfficialSites) {
        officialSites_.push_back({translator_.tr("platform." + std::string(site.platform)), site.url});
    }
}

bool StoreViewModel::bind(Rml::Context& context) {
    Rml::DataModelConstructor ctor = context.CreateDataModel("store");
    if (!ctor) {
        return false;
    }
    if (auto row = ctor.RegisterStruct<StoreLinkRowVM>()) {
        row.RegisterMember("name", &StoreLinkRowVM::name);
        row.RegisterMember("url", &StoreLinkRowVM::url);
    }
    ctor.RegisterArray<std::vector<StoreLinkRowVM>>();
    ctor.Bind("official_sites", &officialSites_);
    ctor.Bind("custom_sites", &customSites_);
    ctor.Bind("name", &name_);
    ctor.Bind("url", &url_);
    ctor.Bind("status", &status_);
    ctor.Bind("custom_sites_writable", &customSitesWritable_);
    ctor.BindEventCallback("name_changed", &StoreViewModel::onNameChanged, this);
    ctor.BindEventCallback("url_changed", &StoreViewModel::onUrlChanged, this);
    ctor.BindEventCallback("open_official", &StoreViewModel::onOpenOfficial, this);
    ctor.BindEventCallback("open_custom", &StoreViewModel::onOpenCustom, this);
    ctor.BindEventCallback("add", &StoreViewModel::onAdd, this);
    ctor.BindEventCallback("remove", &StoreViewModel::onRemove, this);
    ctor.BindEventCallback("rescan", &StoreViewModel::onRescan, this);
    model_ = ctor.GetModelHandle();
    return true;
}

void StoreViewModel::refresh() {
    const auto saved = storage_.setting(std::string(kCustomSitesSetting));
    const auto links = parseStoreLinks(saved.value_or(""));
    if (!links) {
        customSitesWritable_ = false;
        customSites_.clear();
        setStatus("store.load_failed");
    } else {
        customSitesWritable_ = true;
        customSites_ = rows(*links);
        status_.clear();
        if (model_) {
            model_.DirtyVariable("status");
            model_.DirtyVariable("custom_sites");
            model_.DirtyVariable("custom_sites_writable");
        }
    }
}

void StoreViewModel::onNameChanged(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    name_ = args.empty() ? Rml::String() : args[0].Get<Rml::String>();
}

void StoreViewModel::onUrlChanged(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    url_ = args.empty() ? Rml::String() : args[0].Get<Rml::String>();
}

void StoreViewModel::onOpenOfficial(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    const int index = args.empty() ? -1 : args[0].Get<int>(-1);
    if (index < 0 || index >= static_cast<int>(kOfficialSites.size())) {
        setStatus("store.open_failed");
        return;
    }
    open(kOfficialSites[static_cast<std::size_t>(index)].url);
}

void StoreViewModel::onOpenCustom(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    const int index = args.empty() ? -1 : args[0].Get<int>(-1);
    if (index < 0 || index >= static_cast<int>(customSites_.size())) {
        setStatus("store.open_failed");
        return;
    }
    open(customSites_[static_cast<std::size_t>(index)].url);
}

void StoreViewModel::onAdd(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
    if (!customSitesWritable_) {
        setStatus("store.load_failed");
        return;
    }
    const auto name = normalizeStoreLinkName(name_);
    if (!name) {
        setStatus("store.invalid_name");
        return;
    }
    const auto normalizedUrl = normalizeHttpsUrl(url_);
    if (!normalizedUrl) {
        setStatus("store.invalid_url");
        return;
    }
    const auto links = parseStoreLinks(storage_.setting(std::string(kCustomSitesSetting)).value_or(""));
    if (!links) {
        customSitesWritable_ = false;
        setStatus("store.load_failed");
        return;
    }
    if (std::ranges::any_of(*links, [&normalizedUrl](const StoreLink& link) { return link.url == *normalizedUrl; })) {
        setStatus("store.duplicate_url");
        return;
    }

    auto next = *links;
    next.push_back({*name, *normalizedUrl});
    if (save(std::move(next))) {
        name_.clear();
        url_.clear();
        model_.DirtyVariable("name");
        model_.DirtyVariable("url");
    }
}

void StoreViewModel::onRemove(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    if (!customSitesWritable_) {
        setStatus("store.load_failed");
        return;
    }
    const int index = args.empty() ? -1 : args[0].Get<int>(-1);
    if (index < 0 || index >= static_cast<int>(customSites_.size())) {
        setStatus("store.remove_failed");
        return;
    }
    const auto links = parseStoreLinks(storage_.setting(std::string(kCustomSitesSetting)).value_or(""));
    if (!links || index >= static_cast<int>(links->size())) {
        customSitesWritable_ = false;
        setStatus("store.load_failed");
        return;
    }
    auto next = *links;
    next.erase(next.begin() + index);
    (void)save(std::move(next));
}

void StoreViewModel::onRescan(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
    if (!actions_.rescan) {
        setStatus("store.scan_failed");
        return;
    }
    setStatus("store.scanning");
    actions_.rescan([this] { setStatus("store.scan_done"); });
}

void StoreViewModel::setStatus(std::string key) {
    status_ = translator_.tr(key);
    if (model_) {
        model_.DirtyVariable("status");
        model_.DirtyVariable("custom_sites_writable");
    }
}

bool StoreViewModel::save(std::vector<StoreLink> links) {
    const auto encoded = serializeStoreLinks(links);
    if (!encoded) {
        setStatus("store.save_failed");
        return false;
    }
    storage_.setSetting(std::string(kCustomSitesSetting), *encoded);
    customSites_ = rows(links);
    customSitesWritable_ = true;
    status_ = translator_.tr("store.saved");
    if (model_) {
        model_.DirtyVariable("custom_sites");
        model_.DirtyVariable("custom_sites_writable");
        model_.DirtyVariable("status");
    }
    return true;
}

void StoreViewModel::open(std::string_view url) {
    const auto normalized = normalizeHttpsUrl(url);
    if (!normalized || !system_.openUri(*normalized)) {
        setStatus("store.open_failed");
        return;
    }
    setStatus("store.opening");
}

} // namespace hurbex
