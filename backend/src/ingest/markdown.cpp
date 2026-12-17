// Markdown and Obsidian notes.
//
// Business reason: notes are written in Markdown, so their raw text is full
// of syntax: "# Title", "**bold**", "[[Other note|link]]". Indexing it raw
// would make "#" or "**" part of results and snippets, and would hide the
// words inside links. So the indexed text is the note with the syntax
// removed, while the viewer still shows the original Markdown.

#include <string>
#include <string_view>
#include <vector>

#include "search/ingest/document.hpp"
#include "search/text/unicode.hpp"

namespace search::ingest {

namespace {

std::string_view trim_left(std::string_view s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.remove_prefix(1);
    return s;
}

std::string_view trim(std::string_view s) {
    s = trim_left(s);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t')) s.remove_suffix(1);
    return s;
}

bool is_ascii_digit(char c) { return c >= '0' && c <= '9'; }
bool is_ascii_space(char c) { return c == ' ' || c == '\t' || c == '\n'; }

/// Splits "---\n<yaml>\n---\n<body>" into the YAML part and the body.
/// Returns false when the note has no front matter.
bool split_front_matter(std::string_view text, std::string_view& yaml, std::string_view& body) {
    if (!text.starts_with("---\n")) {
        return false;
    }
    const std::size_t end = text.find("\n---", 3);
    if (end == std::string_view::npos) {
        return false;
    }
    yaml = text.substr(4, end + 1 > 4 ? end + 1 - 4 : 0);
    std::size_t rest = end + 4;  // past "\n---"
    if (rest < text.size() && text[rest] == '\n') ++rest;
    body = rest < text.size() ? text.substr(rest) : std::string_view{};
    return true;
}

/// The value of "title: ..." in front matter, without quotes ("" if none).
std::string front_matter_title(std::string_view yaml) {
    std::size_t start = 0;
    while (start < yaml.size()) {
        std::size_t end = yaml.find('\n', start);
        if (end == std::string_view::npos) end = yaml.size();
        std::string_view line = trim(yaml.substr(start, end - start));
        if (line.starts_with("title:")) {
            std::string_view value = trim(line.substr(6));
            if (value.size() >= 2 && (value.front() == '"' || value.front() == '\'') && value.back() == value.front()) {
                value = value.substr(1, value.size() - 2);
            }
            return std::string(value);
        }
        start = end + 1;
    }
    return "";
}

/// Removes block-level marks at the start of a line:
/// "## Title" -> "Title", "> quote" -> "quote", "- [ ] task" -> "task", "1. item" -> "item".
std::string_view strip_line_prefix(std::string_view line) {
    line = trim_left(line);

    // Headings: 1 to 6 '#' followed by a space.
    std::size_t hashes = 0;
    while (hashes < line.size() && line[hashes] == '#') ++hashes;
    if (hashes >= 1 && hashes <= 6 && hashes < line.size() && line[hashes] == ' ') {
        return trim_left(line.substr(hashes));
    }

    // Quotes, possibly nested: "> > text".
    while (line.starts_with(">")) {
        line = trim_left(line.substr(1));
    }

    // List items: "- ", "* ", "+ ", "12. ".
    if (line.size() >= 2 && (line[0] == '-' || line[0] == '*' || line[0] == '+') && line[1] == ' ') {
        line = trim_left(line.substr(2));
    } else {
        std::size_t digits = 0;
        while (digits < line.size() && is_ascii_digit(line[digits])) ++digits;
        if (digits > 0 && digits + 1 < line.size() && line[digits] == '.' && line[digits + 1] == ' ') {
            line = trim_left(line.substr(digits + 2));
        }
    }

    // Task boxes: "[ ] " or "[x] ".
    if (line.starts_with("[ ] ") || line.starts_with("[x] ") || line.starts_with("[X] ")) {
        line = line.substr(4);
    }
    return line;
}

/// Inline syntax inside one line of text.
std::string strip_inline(std::string_view line) {
    std::string out;
    out.reserve(line.size());

    for (std::size_t i = 0; i < line.size();) {
        const std::string_view rest = line.substr(i);

        // Obsidian embeds "![[picture.png]]": no text to keep.
        if (rest.starts_with("![[")) {
            const std::size_t close = rest.find("]]");
            if (close != std::string_view::npos) {
                i += close + 2;
                continue;
            }
        }
        // Wiki links "[[Note]]", "[[Note|label]]", "[[Note#Heading]]".
        if (rest.starts_with("[[")) {
            const std::size_t close = rest.find("]]");
            if (close != std::string_view::npos) {
                std::string_view inner = rest.substr(2, close - 2);
                const std::size_t bar = inner.find('|');
                if (bar != std::string_view::npos) {
                    out += inner.substr(bar + 1);  // the label is what the reader sees
                } else {
                    for (char c : inner) out += (c == '#') ? ' ' : c;  // "Note#Heading" -> "Note Heading"
                }
                i += close + 2;
                continue;
            }
        }
        // Images "![alt](url)" and links "[text](url)": keep alt / text.
        const bool image = rest.starts_with("![");
        if (image || rest.starts_with("[")) {
            const std::size_t open = image ? 2 : 1;
            const std::size_t close = rest.find("](");
            const std::size_t end = close == std::string_view::npos ? close : rest.find(')', close + 2);
            if (close != std::string_view::npos && end != std::string_view::npos) {
                out += rest.substr(open, close - open);
                i += end + 1;
                continue;
            }
        }
        // Emphasis and code marks: **, __, ~~, *, `.
        if (rest.starts_with("**") || rest.starts_with("__") || rest.starts_with("~~")) {
            i += 2;
            continue;
        }
        if (rest.front() == '*' || rest.front() == '`') {
            i += 1;
            continue;
        }
        // Tags "#sql" -> "sql" (only at the start of a word).
        if (rest.front() == '#' && rest.size() > 1 && !is_ascii_space(rest[1]) && (out.empty() || is_ascii_space(out.back()))) {
            i += 1;
            continue;
        }

        out += rest.front();
        ++i;
    }
    return out;
}

}  // namespace

std::string strip_markdown(std::string_view markdown) {
    std::string_view yaml;
    std::string_view body = markdown;
    split_front_matter(markdown, yaml, body);

    std::string out;
    out.reserve(body.size());
    bool in_code_block = false;

    std::size_t start = 0;
    while (start <= body.size()) {
        std::size_t end = body.find('\n', start);
        if (end == std::string_view::npos) end = body.size();
        const std::string_view line = body.substr(start, end - start);

        const std::string_view trimmed = trim_left(line);
        if (trimmed.starts_with("```") || trimmed.starts_with("~~~")) {
            in_code_block = !in_code_block;  // the fence line itself is dropped
        } else if (in_code_block) {
            out += line;  // code stays as written: words in it are searchable
            out += '\n';
        } else {
            out += strip_inline(strip_line_prefix(line));
            out += '\n';
        }

        if (end == body.size()) break;
        start = end + 1;
    }

    // Drop the trailing newline we added after the last line.
    while (!out.empty() && out.back() == '\n') out.pop_back();
    return out;
}

ExtractedDocument extract_markdown(std::string_view path, std::string_view bytes) {
    ExtractedDocument doc;
    doc.type = DocumentType::markdown;
    doc.content = text::sanitize_utf8(bytes);
    doc.plain = strip_markdown(doc.content);

    // Obsidian notes are named by their file; a "title:" property wins.
    std::string_view yaml;
    std::string_view body;
    std::string title;
    if (split_front_matter(doc.content, yaml, body)) {
        title = front_matter_title(yaml);
    }
    doc.title = title.empty() ? title_from_path(path) : title;
    return doc;
}

}  // namespace search::ingest
