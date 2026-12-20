#include "hurbex/ui/StoreLinks.h"

#include <yyjson.h>

#include <cstdlib>

namespace hurbex {
namespace {

std::string_view trim(std::string_view text) {
    constexpr std::string_view whitespace = " \t\r\n";
    const auto first = text.find_first_not_of(whitespace);
    if (first == std::string_view::npos) {
        return {};
    }
    return text.substr(first, text.find_last_not_of(whitespace) - first + 1);
}

bool hasControl(std::string_view text) {
    for (const unsigned char c : text) {
        if (c < 0x20 || c == 0x7f) {
            return true;
        }
    }
    return false;
}

bool hasControlOrWhitespace(std::string_view text) {
    if (hasControl(text)) {
        return true;
    }
    for (const unsigned char c : text) {
        if (c == 0x20) {
            return true;
        }
    }
    return false;
}

std::size_t utf8Characters(std::string_view text) {
    std::size_t count = 0;
    for (const unsigned char c : text) {
        if ((c & 0xc0) != 0x80) {
            ++count;
        }
    }
    return count;
}

} // namespace

std::optional<std::string> normalizeStoreLinkName(std::string_view name) {
    name = trim(name);
    if (name.empty() || utf8Characters(name) > 80 || hasControl(name)) {
        return std::nullopt;
    }
    return std::string(name);
}

std::optional<std::string> normalizeHttpsUrl(std::string_view url) {
    url = trim(url);
    constexpr std::string_view scheme = "https://";
    if (url.size() <= scheme.size() || url.size() > 2048) {
        return std::nullopt;
    }

    for (std::size_t i = 0; i < scheme.size(); ++i) {
        char c = url[i];
        if (c >= 'A' && c <= 'Z') {
            c = static_cast<char>(c - 'A' + 'a');
        }
        if (c != scheme[i]) {
            return std::nullopt;
        }
    }

    const auto authorityEnd = url.find_first_of("/?#", scheme.size());
    const auto authority = url.substr(scheme.size(), authorityEnd == std::string_view::npos
                                                         ? std::string_view::npos
                                                         : authorityEnd - scheme.size());
    if (authority.empty() || authority.front() == ':' || authority.back() == ':' ||
        authority.find('@') != std::string_view::npos ||
        url.find('\\') != std::string_view::npos || hasControlOrWhitespace(url)) {
        return std::nullopt;
    }

    std::string normalized(url);
    normalized.replace(0, scheme.size(), "https://");
    return normalized;
}

std::optional<std::vector<StoreLink>> parseStoreLinks(std::string_view json) {
    if (json.empty()) {
        return std::vector<StoreLink>{};
    }
    yyjson_doc* doc = yyjson_read(json.data(), json.size(), 0);
    if (doc == nullptr) {
        return std::nullopt;
    }

    std::vector<StoreLink> links;
    yyjson_val* root = yyjson_doc_get_root(doc);
    if (!yyjson_is_arr(root)) {
        yyjson_doc_free(doc);
        return std::nullopt;
    }

    const std::size_t count = yyjson_arr_size(root);
    for (std::size_t index = 0; index < count; ++index) {
        yyjson_val* item = yyjson_arr_get(root, index);
        if (!yyjson_is_obj(item)) {
            yyjson_doc_free(doc);
            return std::nullopt;
        }
        yyjson_val* nameValue = yyjson_obj_get(item, "name");
        yyjson_val* urlValue = yyjson_obj_get(item, "url");
        if (!yyjson_is_str(nameValue) || !yyjson_is_str(urlValue)) {
            yyjson_doc_free(doc);
            return std::nullopt;
        }
        const auto name = normalizeStoreLinkName(yyjson_get_str(nameValue));
        const auto url = normalizeHttpsUrl(yyjson_get_str(urlValue));
        if (!name || !url) {
            yyjson_doc_free(doc);
            return std::nullopt;
        }
        links.push_back({*name, *url});
    }

    yyjson_doc_free(doc);
    return links;
}

std::optional<std::string> serializeStoreLinks(std::span<const StoreLink> links) {
    yyjson_mut_doc* doc = yyjson_mut_doc_new(nullptr);
    if (doc == nullptr) {
        return std::nullopt;
    }
    yyjson_mut_val* root = yyjson_mut_arr(doc);
    if (root == nullptr) {
        yyjson_mut_doc_free(doc);
        return std::nullopt;
    }
    yyjson_mut_doc_set_root(doc, root);

    for (const auto& link : links) {
        const auto name = normalizeStoreLinkName(link.name);
        const auto url = normalizeHttpsUrl(link.url);
        yyjson_mut_val* item = yyjson_mut_arr_add_obj(doc, root);
        if (!name || !url || item == nullptr ||
            !yyjson_mut_obj_add_strcpy(doc, item, "name", name->c_str()) ||
            !yyjson_mut_obj_add_strcpy(doc, item, "url", url->c_str())) {
            yyjson_mut_doc_free(doc);
            return std::nullopt;
        }
    }

    char* json = yyjson_mut_write(doc, YYJSON_WRITE_NOFLAG, nullptr);
    if (json == nullptr) {
        yyjson_mut_doc_free(doc);
        return std::nullopt;
    }
    std::string result(json);
    std::free(json);
    yyjson_mut_doc_free(doc);
    return result;
}

} // namespace hurbex
