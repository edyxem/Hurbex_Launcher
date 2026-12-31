#include "hurbex/ui/Translator.h"

#include "hurbex/core/ReadFile.h"

#include <yyjson.h>

namespace hurbex {
namespace {

// {"home": {"play": "Jouer"}} -> "home.play" = "Jouer"
void flatten(yyjson_val* obj, const std::string& prefix, std::unordered_map<std::string, std::string>& out) {
    yyjson_obj_iter it = yyjson_obj_iter_with(obj);
    yyjson_val* key = nullptr;
    while ((key = yyjson_obj_iter_next(&it)) != nullptr) {
        yyjson_val* val = yyjson_obj_iter_get_val(key);
        const std::string name = prefix.empty() ? yyjson_get_str(key) : prefix + "." + yyjson_get_str(key);
        if (yyjson_is_obj(val)) {
            flatten(val, name, out);
        } else if (yyjson_is_str(val)) {
            out[name] = yyjson_get_str(val);
        }
    }
}

} // namespace

bool Translator::load(const std::filesystem::path& jsonFile) {
    const auto text = readFile(jsonFile);
    if (!text) {
        return false;
    }
    yyjson_doc* doc = yyjson_read(text->data(), text->size(), 0);
    if (doc == nullptr) {
        return false;
    }
    strings_.clear();
    if (yyjson_val* root = yyjson_doc_get_root(doc); yyjson_is_obj(root)) {
        flatten(root, "", strings_);
    }
    yyjson_doc_free(doc);
    return true;
}

std::string Translator::tr(const std::string& key) const {
    const auto it = strings_.find(key);
    return it == strings_.end() ? key : it->second;
}

} // namespace hurbex
