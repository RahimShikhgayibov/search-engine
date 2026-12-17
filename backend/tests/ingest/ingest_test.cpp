#include "search/ingest/document.hpp"

#include <gtest/gtest.h>

#include <stdexcept>
#include <string>

#include "../support/pdf_fixture.hpp"

using namespace search::ingest;

// ── Paths and types ──────────────────────────────────────────────────────────

TEST(Ingest, TitleComesFromTheFileName) {
    EXPECT_EQ(title_from_path("SQL/Lateral join.md"), "Lateral join");
    EXPECT_EQ(title_from_path("notes.txt"), "notes");
    EXPECT_EQ(title_from_path("C:\\docs\\lecture.pdf"), "lecture");
    EXPECT_EQ(title_from_path("README"), "README");
    EXPECT_EQ(title_from_path(".hidden"), ".hidden");
}

TEST(Ingest, TypeComesFromTheExtension) {
    EXPECT_EQ(type_from_path("a.pdf"), DocumentType::pdf);
    EXPECT_EQ(type_from_path("a.PDF"), DocumentType::pdf);
    EXPECT_EQ(type_from_path("a.txt"), DocumentType::text);
    EXPECT_EQ(type_from_path("dir/a.md"), DocumentType::markdown);
    EXPECT_EQ(type_from_path("photo.png"), std::nullopt);
    EXPECT_EQ(type_from_path("noextension"), std::nullopt);
}

TEST(Ingest, UnsupportedFilesAreRejected) {
    EXPECT_THROW((void)extract("photo.png", "x"), std::invalid_argument);
}

// ── Plain text ───────────────────────────────────────────────────────────────

TEST(Ingest, TextFilesAreKeptAsTheyAreButCleaned) {
    const auto doc = extract("notes.txt", "\xEF\xBB\xBFline one\r\nline two\xFF");

    EXPECT_EQ(doc.type, DocumentType::text);
    EXPECT_EQ(doc.title, "notes");
    EXPECT_EQ(doc.content, "line one\nline two\xEF\xBF\xBD");  // BOM dropped, CRLF -> LF, bad byte -> �
    EXPECT_EQ(doc.plain, doc.content);
}

// ── Markdown / Obsidian ──────────────────────────────────────────────────────

TEST(Markdown, RemovesHeadingsEmphasisAndCodeMarks) {
    EXPECT_EQ(strip_markdown("# Title\n\nSome **bold**, *italic*, ~~old~~ and `code`."),
              "Title\n\nSome bold, italic, old and code.");
}

TEST(Markdown, KeepsTheTextOfLinks) {
    EXPECT_EQ(strip_markdown("See [[Joins]] and [[Joins|SQL joins]]."), "See Joins and SQL joins.");
    EXPECT_EQ(strip_markdown("[[Note#Heading]]"), "Note Heading");
    EXPECT_EQ(strip_markdown("Read [the docs](https://example.org)."), "Read the docs.");
    EXPECT_EQ(strip_markdown("![diagram](a.png) and ![[photo.png]] end"), "diagram and  end");
}

TEST(Markdown, RemovesListQuoteAndTaskMarks) {
    EXPECT_EQ(strip_markdown("- one\n* two\n+ three\n12. four\n> quoted\n- [ ] task\n- [x] done"),
              "one\ntwo\nthree\nfour\nquoted\ntask\ndone");
}

TEST(Markdown, KeepsCodeBlockContentButNotTheFences) {
    EXPECT_EQ(strip_markdown("```sql\nSELECT * FROM t;\n```\nafter"), "SELECT * FROM t;\nafter");
}

TEST(Markdown, TagsLoseTheirHashButHeadingsNeedASpace) {
    EXPECT_EQ(strip_markdown("Tags: #sql #interview"), "Tags: sql interview");
    EXPECT_EQ(strip_markdown("#notaheading"), "notaheading");
    EXPECT_EQ(strip_markdown("C# and F#"), "C# and F#");  // not tags: '#' is not at a word start
}

TEST(Markdown, DropsFrontMatterAndUsesItsTitle) {
    const auto doc = extract("SQL/joins.md", "---\ntitle: \"Joins in SQL\"\ntags: [sql]\n---\n# Joins\nBody text");

    EXPECT_EQ(doc.type, DocumentType::markdown);
    EXPECT_EQ(doc.title, "Joins in SQL");
    EXPECT_EQ(doc.plain, "Joins\nBody text");
    // The viewer still gets the note exactly as written.
    EXPECT_TRUE(doc.content.starts_with("---\ntitle:"));
}

TEST(Markdown, TitleFallsBackToTheFileName) {
    EXPECT_EQ(extract("Algorithms/Binary search.md", "# Something else").title, "Binary search");
}

TEST(Markdown, KeepsAzerbaijaniText) {
    EXPECT_EQ(strip_markdown("## Şəhər\n**Bakı** gözəldir"), "Şəhər\nBakı gözəldir");
}

// ── PDF ──────────────────────────────────────────────────────────────────────

TEST(Pdf, ReadsTheTextOfEveryPage) {
    const std::string bytes = search::testing::make_pdf({"Hello page one", "BM25 ranking on page two"});

    const auto doc = extract("lectures/IR lecture.pdf", bytes);

    EXPECT_EQ(doc.type, DocumentType::pdf);
    EXPECT_EQ(doc.title, "IR lecture");
    EXPECT_NE(doc.plain.find("Hello page one"), std::string::npos);
    EXPECT_NE(doc.plain.find("BM25 ranking on page two"), std::string::npos);
    EXPECT_EQ(doc.content, doc.plain);
    EXPECT_EQ(doc.plain.find('\f'), std::string::npos);  // no page-break characters left
}

TEST(Pdf, KnowsOnWhichPageATextIs) {
    const auto doc = extract("a.pdf", search::testing::make_pdf({"first", "second", "third"}));

    ASSERT_EQ(doc.page_starts.size(), 3u);
    EXPECT_EQ(doc.page_at(doc.plain.find("first")), 1u);
    EXPECT_EQ(doc.page_at(doc.plain.find("second")), 2u);
    EXPECT_EQ(doc.page_at(doc.plain.find("third")), 3u);
}

TEST(Pdf, BrokenFilesThrow) {
    EXPECT_THROW((void)extract("broken.pdf", "this is not a pdf"), std::runtime_error);
}

TEST(Ingest, DocumentsWithoutPagesAreOnPageOne) {
    const auto doc = extract("a.txt", "text");
    EXPECT_EQ(doc.page_at(0), 1u);
    EXPECT_EQ(doc.page_at(999), 1u);
}
