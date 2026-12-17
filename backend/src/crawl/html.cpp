#include "search/crawl/html.hpp"

#include <algorithm>
#include <cctype>
#include <memory>

#include <gumbo.h>

namespace search::crawl {

namespace {

/// Elements whose content a reader never sees as text.
bool is_hidden(GumboTag tag) {
    switch (tag) {
        case GUMBO_TAG_SCRIPT:
        case GUMBO_TAG_STYLE:
        case GUMBO_TAG_NOSCRIPT:
        case GUMBO_TAG_TEMPLATE:
        case GUMBO_TAG_SVG:
        case GUMBO_TAG_IFRAME:
        case GUMBO_TAG_OBJECT:
        case GUMBO_TAG_CANVAS:
        case GUMBO_TAG_HEAD:
        // Menus repeat on every page of a site; they would only add noise.
        case GUMBO_TAG_NAV:
            return true;
        default:
            return false;
    }
}

/// Elements that start a new line of text.
bool is_block(GumboTag tag) {
    switch (tag) {
        case GUMBO_TAG_P: case GUMBO_TAG_DIV: case GUMBO_TAG_BR: case GUMBO_TAG_LI:
        case GUMBO_TAG_UL: case GUMBO_TAG_OL: case GUMBO_TAG_DL: case GUMBO_TAG_DT: case GUMBO_TAG_DD:
        case GUMBO_TAG_H1: case GUMBO_TAG_H2: case GUMBO_TAG_H3: case GUMBO_TAG_H4: case GUMBO_TAG_H5: case GUMBO_TAG_H6:
        case GUMBO_TAG_TR: case GUMBO_TAG_TABLE: case GUMBO_TAG_SECTION: case GUMBO_TAG_ARTICLE:
        case GUMBO_TAG_HEADER: case GUMBO_TAG_FOOTER: case GUMBO_TAG_MAIN: case GUMBO_TAG_ASIDE:
        case GUMBO_TAG_PRE: case GUMBO_TAG_BLOCKQUOTE: case GUMBO_TAG_FIGURE: case GUMBO_TAG_FIGCAPTION:
        case GUMBO_TAG_HR:
            return true;
        default:
            return false;
    }
}

std::string lower(std::string_view s) {
    std::string out(s);
    std::ranges::transform(out, out.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return out;
}

/// Runs of spaces -> one space; runs of line breaks -> one line break, so
/// every block (paragraph, list item, heading) is one line of text.
std::string tidy(std::string_view raw) {
    std::string out;
    out.reserve(raw.size());
    bool newline = false;
    bool space = false;
    for (char c : raw) {
        if (c == '\n') {
            newline = true;
            continue;
        }
        if (c == ' ' || c == '\t' || c == '\r' || c == '\f' || c == '\v') {
            space = true;
            continue;
        }
        if (!out.empty()) {
            if (newline) out += '\n';
            else if (space) out += ' ';
        }
        newline = false;
        space = false;
        out += c;
    }
    return out;
}

/// All text inside a node (for <title> and <h1>).
void collect_all_text(const GumboNode* node, std::string& out) {
    if (node->type == GUMBO_NODE_TEXT || node->type == GUMBO_NODE_WHITESPACE || node->type == GUMBO_NODE_CDATA) {
        out += node->v.text.text;
        return;
    }
    if (node->type != GUMBO_NODE_ELEMENT && node->type != GUMBO_NODE_TEMPLATE) return;
    const GumboVector& children = node->v.element.children;
    for (unsigned i = 0; i < children.length; ++i) {
        collect_all_text(static_cast<const GumboNode*>(children.data[i]), out);
    }
}

struct Walker {
    HtmlPage page;
    std::string raw_text;
    std::string first_h1;

    void walk(const GumboNode* node) {
        if (node->type == GUMBO_NODE_TEXT || node->type == GUMBO_NODE_WHITESPACE || node->type == GUMBO_NODE_CDATA) {
            raw_text += node->v.text.text;
            return;
        }
        if (node->type != GUMBO_NODE_ELEMENT && node->type != GUMBO_NODE_DOCUMENT) return;

        const GumboVector* children = nullptr;
        if (node->type == GUMBO_NODE_DOCUMENT) {
            children = &node->v.document.children;
        } else {
            const GumboElement& element = node->v.element;
            inspect(element);
            if (is_hidden(element.tag)) {
                // <head> is hidden as text, but its <title> and <meta> matter.
                if (element.tag == GUMBO_TAG_HEAD) walk_head(element);
                // Menu text is skipped, but menu links are how a crawler
                // finds the rest of the site.
                if (element.tag == GUMBO_TAG_NAV) collect_links(node);
                return;
            }
            children = &element.children;
        }

        const bool block = node->type == GUMBO_NODE_ELEMENT && is_block(node->v.element.tag);
        if (block) raw_text += '\n';
        for (unsigned i = 0; i < children->length; ++i) {
            walk(static_cast<const GumboNode*>(children->data[i]));
        }
        if (block) raw_text += '\n';
    }

    /// Links, the first <h1>, robots meta tags.
    void inspect(const GumboElement& element) {
        if (element.tag == GUMBO_TAG_A) {
            if (const GumboAttribute* href = gumbo_get_attribute(&element.attributes, "href")) {
                page.links.emplace_back(href->value);
            }
        } else if (element.tag == GUMBO_TAG_H1 && first_h1.empty()) {
            for (unsigned i = 0; i < element.children.length; ++i) {
                collect_all_text(static_cast<const GumboNode*>(element.children.data[i]), first_h1);
            }
        }
    }

    void collect_links(const GumboNode* node) {
        if (node->type != GUMBO_NODE_ELEMENT) return;
        const GumboElement& element = node->v.element;
        if (element.tag == GUMBO_TAG_A) {
            if (const GumboAttribute* href = gumbo_get_attribute(&element.attributes, "href")) {
                page.links.emplace_back(href->value);
            }
        }
        for (unsigned i = 0; i < element.children.length; ++i) {
            collect_links(static_cast<const GumboNode*>(element.children.data[i]));
        }
    }

    void walk_head(const GumboElement& head) {
        for (unsigned i = 0; i < head.children.length; ++i) {
            const auto* child = static_cast<const GumboNode*>(head.children.data[i]);
            if (child->type != GUMBO_NODE_ELEMENT) continue;
            const GumboElement& element = child->v.element;
            if (element.tag == GUMBO_TAG_TITLE && page.title.empty()) {
                collect_all_text(child, page.title);
            } else if (element.tag == GUMBO_TAG_META) {
                const GumboAttribute* name = gumbo_get_attribute(&element.attributes, "name");
                const GumboAttribute* content = gumbo_get_attribute(&element.attributes, "content");
                if (name && content && lower(name->value) == "robots") {
                    const std::string value = lower(content->value);
                    page.noindex = page.noindex || value.find("noindex") != std::string::npos || value.find("none") != std::string::npos;
                    page.nofollow = page.nofollow || value.find("nofollow") != std::string::npos || value.find("none") != std::string::npos;
                }
            }
        }
    }
};

struct OutputDeleter {
    void operator()(GumboOutput* output) const { gumbo_destroy_output(&kGumboDefaultOptions, output); }
};

}  // namespace

HtmlPage parse_html(std::string_view html) {
    const std::unique_ptr<GumboOutput, OutputDeleter> output(
        gumbo_parse_with_options(&kGumboDefaultOptions, html.data(), html.size()));

    Walker walker;
    walker.walk(output->document);

    HtmlPage page = std::move(walker.page);
    page.text = tidy(walker.raw_text);
    page.title = tidy(page.title.empty() ? walker.first_h1 : page.title);
    return page;
}

}  // namespace search::crawl
