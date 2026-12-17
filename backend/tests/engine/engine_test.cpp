#include "search/engine/engine.hpp"
#include "search/text/unicode.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

#include "../support/pdf_fixture.hpp"

namespace fs = std::filesystem;
using namespace search::engine;

namespace {

/// A fresh, empty data folder per test, deleted afterwards.
class TempDir {
public:
    TempDir() {
        std::random_device rd;
        path_ = fs::temp_directory_path() / ("search-engine-test-" + std::to_string(rd()) + std::to_string(rd()));
        fs::create_directories(path_);
    }
    ~TempDir() {
        std::error_code ignored;
        fs::remove_all(path_, ignored);
    }
    [[nodiscard]] const fs::path& path() const { return path_; }

private:
    fs::path path_;
};

/// A crawler that "visits" fixed pages, so website tests need no network.
CrawlFunction fake_crawler(std::vector<CrawledPage> pages) {
    return [pages](const CrawlRequest& request, std::stop_token, const std::function<bool(CrawledPage)>& on_page) {
        if (request.start_url.find("unreachable") != std::string::npos) {
            throw std::runtime_error("Could not connect to the site.");
        }
        int sent = 0;
        for (const CrawledPage& page : pages) {
            if (sent == request.max_pages || !on_page(page)) return;
            ++sent;
        }
    };
}

SearchRequest query(std::string q) {
    SearchRequest request;
    request.q = std::move(q);
    return request;
}

struct EngineTest : ::testing::Test {
    TempDir dir;
    std::unique_ptr<Engine> engine = make_engine();

    std::unique_ptr<Engine> make_engine() {
        EngineOptions options;
        options.data_dir = dir.path();
        options.crawl = fake_crawler({
            {.url = "https://docs.example.org/guide/", .title = "Guide", .text = "Welcome to the BM25 guide."},
            {.url = "https://docs.example.org/guide/tries", .title = "Tries", .text = "A trie stores prefixes."},
        });
        return std::make_unique<Engine>(options);
    }

    Source upload_notes() {
        return engine->add_upload("Course", SourceKind::files, "",
                                  {
                                      {.path = "notes.txt", .bytes = "Binary search halves the range."},
                                      {.path = "Şəhər.md", .bytes = "# Şəhər\n\nBakı **gözəl** şəhərdir."},
                                      {.path = "lecture.pdf", .bytes = search::testing::make_pdf({"Introduction to the course", "BM25 ranking explained"})},
                                      {.path = "photo.png", .bytes = "not a document"},
                                  });
    }
};

}  // namespace

// ── Uploading ────────────────────────────────────────────────────────────────

TEST_F(EngineTest, AnUploadStartsIndexingAndBecomesReady) {
    const Source added = upload_notes();
    EXPECT_EQ(added.status, SourceStatus::indexing);
    EXPECT_EQ(added.name, "Course");

    engine->wait_idle();

    const auto sources = engine->list_sources();
    ASSERT_EQ(sources.size(), 1u);
    EXPECT_EQ(sources[0].status, SourceStatus::ready);
    EXPECT_EQ(sources[0].document_count, 3u);  // the .png was skipped
}

TEST_F(EngineTest, RejectsUploadsWithNothingUsable) {
    try {
        (void)engine->add_upload("x", SourceKind::files, "", {{.path = "a.png", .bytes = "x"}});
        FAIL() << "expected an error";
    } catch (const EngineError& e) {
        EXPECT_EQ(e.status(), 400);
    }
}

TEST_F(EngineTest, RejectsFilesOver100Megabytes) {
    try {
        (void)engine->add_upload("x", SourceKind::files, "",
                                 {{.path = "big.pdf", .bytes = std::string(std::size_t{100} * 1024 * 1024 + 1, 'a')}});
        FAIL() << "expected an error";
    } catch (const EngineError& e) {
        EXPECT_EQ(e.status(), 413);
        EXPECT_NE(std::string(e.what()).find("max 100 MB"), std::string::npos) << e.what();
    }
}

TEST_F(EngineTest, ObsidianVaultsKeepNotesOnlyWithPathsInsideTheVault) {
    const Source vault = engine->add_upload("", SourceKind::obsidian, "",
                                            {
                                                {.path = "Study/SQL/Lateral.md", .bytes = "A LATERAL join."},
                                                {.path = "Study/.obsidian/workspace.md", .bytes = "internal"},
                                                {.path = "Study/.trash/old.md", .bytes = "deleted note"},
                                                {.path = "Study/diagram.png", .bytes = "image"},
                                            });
    EXPECT_EQ(vault.name, "Study");        // defaults to the folder name
    EXPECT_EQ(vault.vault_name, "Study");
    engine->wait_idle();

    const auto response = engine->search(query("lateral"));
    ASSERT_EQ(response.results.size(), 1u);
    EXPECT_EQ(response.results[0].location.path, "SQL/Lateral.md");
    EXPECT_EQ(response.results[0].source.vault_name, "Study");
    EXPECT_TRUE(engine->search(query("internal")).results.empty());
}

// ── Searching ────────────────────────────────────────────────────────────────

TEST_F(EngineTest, FindsDocumentsWithSnippetsHighlightsAndLocations) {
    upload_notes();
    engine->wait_idle();

    const auto response = engine->search(query("bm25"));

    ASSERT_EQ(response.total, 1u);
    const SearchResult& result = response.results[0];
    EXPECT_EQ(result.title, "lecture");
    EXPECT_EQ(result.location.type, "pdf");
    EXPECT_EQ(result.location.path, "lecture.pdf");
    EXPECT_EQ(result.location.page, 2u);  // "BM25" is on page 2
    EXPECT_NE(result.snippet.find("BM25 ranking explained"), std::string::npos);
    EXPECT_EQ(result.source.name, "Course");
    EXPECT_GT(result.score, 0.0);
    EXPECT_FALSE(result.highlights.empty());
}

TEST_F(EngineTest, PlainSpellingFindsAzerbaijaniTextAndMarksTheOriginal) {
    upload_notes();
    engine->wait_idle();

    const auto response = engine->search(query("seher"));

    ASSERT_EQ(response.results.size(), 1u);
    const SearchResult& result = response.results[0];
    EXPECT_EQ(result.title, "Şəhər");
    EXPECT_EQ(result.location.type, "markdown");
    // The snippet has no Markdown left in it.
    EXPECT_EQ(result.snippet.find('#'), std::string::npos);
    EXPECT_EQ(result.snippet.find("**"), std::string::npos);
    // The title "Şəhər" is highlighted as a whole: 5 UTF-16 units.
    bool title_marked = false;
    for (const auto& h : result.highlights) {
        if (h.field == "title" && h.range == Range{.start = 0, .end = 5}) title_marked = true;
    }
    EXPECT_TRUE(title_marked);
}

TEST_F(EngineTest, ExplanationsAddUpToTheScore) {
    upload_notes();
    engine->wait_idle();
    SearchRequest request = query("binary search range");
    request.explain = true;

    const auto response = engine->search(request);

    ASSERT_FALSE(response.results.empty());
    for (const auto& result : response.results) {
        double sum = 0.0;
        for (const auto& factor : result.explanation) {
            sum += factor.value;
            EXPECT_TRUE(factor.label.starts_with("BM25: '"));
            EXPECT_TRUE(factor.detail.starts_with("tf="));
        }
        EXPECT_NEAR(sum, result.score, 1e-9);
    }
    // Without explain=true there is no breakdown.
    EXPECT_TRUE(engine->search(query("binary")).results[0].explanation.empty());
}

TEST_F(EngineTest, TitleMatchesComeFirstAndShowInTheExplanation) {
    engine->add_upload("Notes", SourceKind::files, "",
                       {{.path = "weekly.txt", .bytes = "This week: ranking with bm25 and tries."},
                        {.path = "BM25.txt", .bytes = "This page: ranking with bm25 and tries."}});
    engine->wait_idle();
    SearchRequest request = query("bm25");
    request.explain = true;

    const auto response = engine->search(request);

    ASSERT_EQ(response.results.size(), 2u);
    EXPECT_EQ(response.results[0].title, "BM25");
    const auto& explanation = response.results[0].explanation;
    ASSERT_EQ(explanation.size(), 2u);
    EXPECT_EQ(explanation[0].label, "BM25: 'bm25'");
    EXPECT_EQ(explanation[1].label, "BM25: 'bm25' in title");
    EXPECT_TRUE(explanation[1].detail.ends_with("boost=1.0")) << explanation[1].detail;
    EXPECT_NEAR(explanation[0].value + explanation[1].value, response.results[0].score, 1e-9);
}

TEST_F(EngineTest, QuotedPhrasesNeedTheWordsSideBySide) {
    engine->add_upload("Notes", SourceKind::files, "",
                       {{.path = "together.txt", .bytes = "Binary search halves the range."},
                        {.path = "apart.txt", .bytes = "Binary trees make search fast."}});
    engine->wait_idle();

    // Without quotes both match; with quotes only the one with the phrase.
    EXPECT_EQ(engine->search(query("binary search")).total, 2u);
    const auto response = engine->search(query("\"binary search\""));

    ASSERT_EQ(response.total, 1u);
    EXPECT_EQ(response.results[0].title, "together");
    EXPECT_FALSE(response.did_you_mean.has_value());
}

TEST_F(EngineTest, PhrasesAndPlainWordsMix) {
    engine->add_upload("Notes", SourceKind::files, "",
                       {{.path = "a.txt", .bytes = "Binary search on a sorted array."},
                        {.path = "b.txt", .bytes = "Binary search, and a trie for prefixes."},
                        {.path = "c.txt", .bytes = "A trie, binary trees and search."}});
    engine->wait_idle();

    const auto response = engine->search(query("\"binary search\" trie"));

    // c has every word but not the phrase: left out. b has both: first.
    ASSERT_EQ(response.total, 2u);
    EXPECT_EQ(response.results[0].title, "b");
    EXPECT_EQ(response.results[1].title, "a");
}

TEST_F(EngineTest, PhraseWordsAreNotGuessedButCorrectionsAreSuggested) {
    engine->add_upload("Notes", SourceKind::files, "", {{.path = "a.txt", .bytes = "Binary search halves the range."}});
    engine->wait_idle();

    // Outside quotes the typo is forgiven...
    EXPECT_EQ(engine->search(query("binarry search")).total, 1u);
    // ...inside quotes it is not, but "Did you mean" keeps the quotes.
    const auto response = engine->search(query("\"binarry search\" range"));

    EXPECT_EQ(response.total, 0u);
    EXPECT_EQ(response.did_you_mean, "\"binary search\" range");
}

TEST_F(EngineTest, AnUnclosedQuoteSearchesThePlainWords) {
    engine->add_upload("Notes", SourceKind::files, "",
                       {{.path = "together.txt", .bytes = "Binary search halves the range."},
                        {.path = "apart.txt", .bytes = "Binary trees make search fast."}});
    engine->wait_idle();

    EXPECT_EQ(engine->search(query("\"binary search")).total, 2u);
}

TEST_F(EngineTest, ThePhraseIsWhatTheSnippetShows) {
    std::string text = "Binary trees come first. ";
    for (int i = 0; i < 40; ++i) text += "Some other words in between. ";
    text += "Then binary search, the real topic.";
    engine->add_upload("Notes", SourceKind::files, "", {{.path = "long.txt", .bytes = text}});
    engine->wait_idle();

    const auto response = engine->search(query("\"binary search\""));

    ASSERT_EQ(response.total, 1u);
    EXPECT_NE(response.results[0].snippet.find("binary search, the real topic"), std::string::npos)
        << response.results[0].snippet;
}

// ── Other forms of a word (stems) ───────────────────────────────────────────

TEST_F(EngineTest, OtherFormsOfAWordAreFoundButTheTypedFormComesFirst) {
    engine->add_upload("Notes", SourceKind::files, "",
                       {{.path = "exact.txt", .bytes = "Notes on indexing a large collection."},
                        {.path = "plural.txt", .bytes = "Notes on indexes of a large collection."},
                        {.path = "other.txt", .bytes = "Notes on trees of a large collection."}});
    engine->wait_idle();
    SearchRequest request = query("indexing");
    request.explain = true;

    const auto response = engine->search(request);

    ASSERT_EQ(response.total, 2u);
    EXPECT_EQ(response.results[0].title, "exact");   // the typed form: word + stem
    EXPECT_EQ(response.results[1].title, "plural");  // another form: stem only
    EXPECT_FALSE(response.did_you_mean.has_value());
    const auto& explanation = response.results[1].explanation;
    ASSERT_EQ(explanation.size(), 1u);
    EXPECT_EQ(explanation[0].label, "BM25: 'indexing (any form)'");
    EXPECT_TRUE(explanation[0].detail.ends_with("weight=0.70")) << explanation[0].detail;
}

TEST_F(EngineTest, HighlightsMarkTheFormsAsWritten) {
    engine->add_upload("Notes", SourceKind::files, "", {{.path = "a.txt", .bytes = "Indexes, INDEXED and indexing."}});
    engine->wait_idle();

    const auto result = engine->search(query("index")).results.at(0);

    // All three forms are marked, each exactly as it is written.
    std::vector<std::string> marked;
    for (const auto& h : result.highlights) {
        if (h.field == "snippet") marked.push_back(result.snippet.substr(h.range.start, h.range.end - h.range.start));
    }
    EXPECT_EQ(marked, (std::vector<std::string>{"Indexes", "INDEXED", "indexing"}));
    // The stored text is unchanged.
    EXPECT_EQ(engine->document(result.id, "index").content, "Indexes, INDEXED and indexing.");
}

TEST_F(EngineTest, AFormThatIsNotInTheTextIsNotATypo) {
    engine->add_upload("Notes", SourceKind::files, "", {{.path = "a.txt", .bytes = "We index the notes."}});
    engine->wait_idle();

    const auto response = engine->search(query("indexing"));

    EXPECT_EQ(response.total, 1u);
    EXPECT_FALSE(response.did_you_mean.has_value());  // not "Did you mean index?"
}

TEST_F(EngineTest, PhrasesStayExact) {
    engine->add_upload("Notes", SourceKind::files, "",
                       {{.path = "a.txt", .bytes = "binary searches"}, {.path = "b.txt", .bytes = "binary search"}});
    engine->wait_idle();

    EXPECT_EQ(engine->search(query("binary search")).total, 2u);    // forms count without quotes
    EXPECT_EQ(engine->search(query("\"binary search\"")).total, 1u);  // quotes mean exactly this
}

TEST_F(EngineTest, AutocompleteOffersRealWordsNotStems) {
    engine->add_upload("Notes", SourceKind::files, "", {{.path = "a.txt", .bytes = "studies studying"}});
    engine->wait_idle();

    // The stem "studi" is not a word anyone would want suggested.
    EXPECT_EQ(engine->suggest("stud", 5), (std::vector<std::string>{"studies", "studying"}));
}

TEST_F(EngineTest, AzerbaijaniFormsFindEachOther) {
    engine->add_upload("Qeydlər", SourceKind::files, "",
                       {{.path = "a.txt", .bytes = "Şəhərdə yaşayıram."},
                        {.path = "b.txt", .bytes = "Şəhərlər böyükdür."},
                        {.path = "c.txt", .bytes = "Bakı gözəl şəhərdir."},
                        {.path = "d.txt", .bytes = "Alma ağacı bağdadır."}});
    engine->wait_idle();

    EXPECT_EQ(engine->search(query("şəhər")).total, 3u);
    EXPECT_EQ(engine->search(query("seherler")).total, 3u);  // typed without ə: still all three
    EXPECT_FALSE(engine->search(query("şəhər")).did_you_mean.has_value());
    EXPECT_EQ(engine->search(query("alma")).total, 1u);
}

TEST_F(EngineTest, AzerbaijaniHomonymsStayApart) {
    engine->add_upload("Qeydlər", SourceKind::files, "",
                       {{.path = "toy.txt", .bytes = "Gəlin toya gəldi."}, {.path = "gel.txt", .bytes = "Tez gəl!"}});
    engine->wait_idle();

    // "gəl" (come) does not find "gəlin" (bride), and the other way round.
    const auto come = engine->search(query("gəl"));
    ASSERT_EQ(come.total, 1u);
    EXPECT_EQ(come.results[0].title, "gel");
    const auto bride = engine->search(query("gəlin"));
    ASSERT_EQ(bride.total, 1u);
    EXPECT_EQ(bride.results[0].title, "toy");
}

TEST_F(EngineTest, AzerbaijaniFormsAreHighlightedAsWritten) {
    engine->add_upload("Qeydlər", SourceKind::files, "", {{.path = "a.txt", .bytes = "Şəhərlərdə və şəhərdə."}});
    engine->wait_idle();

    const auto result = engine->search(query("şəhər")).results.at(0);

    std::vector<std::string> marked;
    for (const auto& h : result.highlights) {
        if (h.field != "snippet") continue;
        // Ranges are UTF-16; these letters are all in the BMP, so convert via code points.
        const std::u32string text = search::text::to_code_points(result.snippet);
        marked.push_back(search::text::from_code_points(text.substr(h.range.start, h.range.end - h.range.start)));
    }
    EXPECT_EQ(marked, (std::vector<std::string>{"Şəhərlərdə", "şəhərdə"}));
}

TEST_F(EngineTest, AWordWithSeveralPossibleStemsCountsOnce) {
    engine->add_upload("Qeydlər", SourceKind::files, "",
                       {{.path = "a.txt", .bytes = "Dərin nəfəs aldı."}, {.path = "b.txt", .bytes = "Onun nəfəsi kəsildi."}});
    engine->wait_idle();
    SearchRequest request = query("nəfəsi");  // stems: nəfə, nəfəs, nəfəsi
    request.explain = true;

    const auto response = engine->search(request);

    ASSERT_EQ(response.total, 2u);
    EXPECT_EQ(response.results[0].title, "b");  // the typed form first
    for (const auto& result : response.results) {
        int any_form = 0;
        for (const auto& line : result.explanation) any_form += line.label.find("(any form)") != std::string::npos;
        EXPECT_LE(any_form, 1) << result.title;  // one "any form" part per word, not one per stem
    }
}

TEST_F(EngineTest, EnglishTextIsNotCutWithAzerbaijaniEndings) {
    engine->add_upload("Notes", SourceKind::files, "", {{.path = "a.txt", .bytes = "The garden is golden."}});
    engine->wait_idle();

    // In an Azerbaijani text "garden" could be gar + -dən; in English text it isn't.
    EXPECT_EQ(engine->search(query("gar")).total, 0u);
}

TEST_F(EngineTest, FiltersBySourceAndPaginates) {
    upload_notes();
    engine->add_upload("Other", SourceKind::files, "", {{.path = "a.txt", .bytes = "binary trees"}, {.path = "b.txt", .bytes = "binary heaps"}});
    engine->wait_idle();
    const std::string other_id = engine->list_sources()[0].id;  // newest first

    EXPECT_EQ(engine->search(query("binary")).total, 3u);

    SearchRequest only_other = query("binary");
    only_other.source = other_id;
    EXPECT_EQ(engine->search(only_other).total, 2u);

    SearchRequest page2 = query("binary");
    page2.page_size = 2;
    page2.page = 2;
    const auto second_page = engine->search(page2);
    EXPECT_EQ(second_page.total, 3u);
    EXPECT_EQ(second_page.results.size(), 1u);
    EXPECT_EQ(second_page.page, 2u);
}

TEST_F(EngineTest, EmptyAndUnknownQueriesFindNothing) {
    upload_notes();
    engine->wait_idle();

    EXPECT_EQ(engine->search(query("")).total, 0u);
    EXPECT_EQ(engine->search(query("!!!")).total, 0u);
    EXPECT_EQ(engine->search(query("nonexistentword")).total, 0u);
}

// ── Documents ────────────────────────────────────────────────────────────────

TEST_F(EngineTest, ShowsADocumentWithItsMatchesMarked) {
    upload_notes();
    engine->wait_idle();
    const std::string id = engine->search(query("seher")).results[0].id;

    const DocumentView view = engine->document(id, "seher");

    EXPECT_EQ(view.content, "# Şəhər\n\nBakı **gözəl** şəhərdir.");  // Markdown as written
    ASSERT_EQ(view.highlights.size(), 2u);
    EXPECT_EQ(view.highlights[0], (Range{.start = 2, .end = 7}));    // "Şəhər" after "# "
    EXPECT_EQ(view.highlights[1], (Range{.start = 24, .end = 32}));  // "şəhərdir": a form of şəhər
    EXPECT_FALSE(view.has_file);
    EXPECT_THROW((void)engine->document("d999", ""), EngineError);
}

TEST_F(EngineTest, PdfsKeepTheirOriginalFile) {
    upload_notes();
    engine->wait_idle();
    const std::string id = engine->search(query("bm25")).results[0].id;

    EXPECT_TRUE(engine->document(id, "bm25").has_file);
    const StoredFile file = engine->document_file(id);
    EXPECT_EQ(file.content_type, "application/pdf");
    EXPECT_TRUE(fs::exists(file.path));
}

// ── Changing sources ─────────────────────────────────────────────────────────

TEST_F(EngineTest, RemovingASourceRemovesItsDocumentsAndFiles) {
    const Source added = upload_notes();
    engine->wait_idle();
    const std::string pdf_id = engine->search(query("bm25")).results[0].id;
    const std::string pdf_path = engine->document_file(pdf_id).path;

    engine->remove(added.id);

    EXPECT_TRUE(engine->list_sources().empty());
    EXPECT_EQ(engine->search(query("binary")).total, 0u);
    EXPECT_FALSE(fs::exists(pdf_path));
    EXPECT_THROW(engine->remove(added.id), EngineError);
}

TEST_F(EngineTest, ReindexKeepsDocumentIds) {
    const Source added = upload_notes();
    engine->wait_idle();
    const std::string before = engine->search(query("binary")).results[0].id;

    const Source again = engine->reindex(added.id);
    EXPECT_EQ(again.status, SourceStatus::indexing);
    engine->wait_idle();

    EXPECT_EQ(engine->list_sources()[0].status, SourceStatus::ready);
    EXPECT_EQ(engine->search(query("binary")).results[0].id, before);
}

TEST_F(EngineTest, EverythingSurvivesARestart) {
    upload_notes();
    engine->wait_idle();
    const std::string id = engine->search(query("binary")).results[0].id;

    engine.reset();             // stop the server...
    engine = make_engine();     // ...and start it again on the same folder

    const auto sources = engine->list_sources();
    ASSERT_EQ(sources.size(), 1u);
    EXPECT_EQ(sources[0].status, SourceStatus::ready);
    EXPECT_EQ(sources[0].document_count, 3u);
    EXPECT_EQ(engine->search(query("binary")).results[0].id, id);
    // New ids continue after the old ones instead of starting over.
    const Source next = engine->add_upload("n", SourceKind::files, "", {{.path = "n.txt", .bytes = "new"}});
    EXPECT_NE(next.id, sources[0].id);
    engine->wait_idle();
}

// ── Warnings: no silent "Ready" ──────────────────────────────────────────────

TEST_F(EngineTest, AScannedPdfIsReportedNotSilentlyReady) {
    // A "scanned" PDF: 3 pages, only page numbers come out as text.
    engine->add_upload("Course", SourceKind::files, "",
                       {{.path = "notes.txt", .bytes = "Binary search halves the range."},
                        {.path = "scan.pdf", .bytes = search::testing::make_pdf({"1", "2", "3"})}});
    engine->wait_idle();

    const Source source = engine->list_sources()[0];

    EXPECT_EQ(source.status, SourceStatus::ready);  // notes.txt is searchable
    EXPECT_EQ(source.document_count, 2u);
    EXPECT_EQ(source.warning,
              "1 PDF has (almost) no text to search (scanned pages? Text recognition is not supported yet): "
              "scan.pdf.");
}

TEST_F(EngineTest, PdfsWithRealTextGiveNoWarning) {
    upload_notes();  // lecture.pdf: 7 words on 2 pages
    engine->wait_idle();

    EXPECT_EQ(engine->list_sources()[0].warning, "");
}

TEST_F(EngineTest, OnlyScannedPdfsMeanFailed) {
    engine->add_upload("Scans", SourceKind::files, "",
                       {{.path = "a.pdf", .bytes = search::testing::make_pdf({"", ""})},
                        {.path = "b.pdf", .bytes = search::testing::make_pdf({"7"})}});
    engine->wait_idle();

    const Source source = engine->list_sources()[0];

    EXPECT_EQ(source.status, SourceStatus::failed);
    EXPECT_TRUE(source.error.starts_with("No text found to search. 2 PDFs have (almost) no text")) << source.error;
    EXPECT_NE(source.error.find("a.pdf, b.pdf"), std::string::npos) << source.error;
    EXPECT_EQ(source.warning, "");
}

TEST_F(EngineTest, UnreadableFilesAreReportedToo) {
    engine->add_upload("Course", SourceKind::files, "",
                       {{.path = "notes.txt", .bytes = "Binary search."},
                        {.path = "broken.pdf", .bytes = "this is not a PDF"}});
    engine->wait_idle();

    const Source source = engine->list_sources()[0];

    EXPECT_EQ(source.status, SourceStatus::ready);
    EXPECT_EQ(source.document_count, 1u);
    EXPECT_TRUE(source.warning.starts_with("1 file could not be read: broken.pdf (")) << source.warning;
}

TEST_F(EngineTest, LongListsOfFilesAreShortened) {
    std::vector<UploadedFile> files{{.path = "ok.txt", .bytes = "text"}};
    for (const char* name : {"a.pdf", "b.pdf", "c.pdf", "d.pdf", "e.pdf"}) {
        files.push_back({.path = name, .bytes = search::testing::make_pdf({""})});
    }
    engine->add_upload("Many", SourceKind::files, "", std::move(files));
    engine->wait_idle();

    EXPECT_NE(engine->list_sources()[0].warning.find("5 PDFs have (almost) no text"), std::string::npos);
    EXPECT_NE(engine->list_sources()[0].warning.find(": a.pdf, b.pdf, c.pdf and 2 more."), std::string::npos)
        << engine->list_sources()[0].warning;
}

TEST_F(EngineTest, EmptyNotesAreNormalNotAWarning) {
    engine->add_upload("Vault", SourceKind::obsidian, "",
                       {{.path = "Vault/Idea.md", .bytes = "An idea."}, {.path = "Vault/Empty.md", .bytes = ""}});
    engine->wait_idle();

    EXPECT_EQ(engine->list_sources()[0].status, SourceStatus::ready);
    EXPECT_EQ(engine->list_sources()[0].warning, "");
}

TEST_F(EngineTest, WarningsSurviveARestart) {
    engine->add_upload("Course", SourceKind::files, "",
                       {{.path = "notes.txt", .bytes = "Binary search."},
                        {.path = "scan.pdf", .bytes = search::testing::make_pdf({""})}});
    engine->wait_idle();
    const std::string warning = engine->list_sources()[0].warning;
    ASSERT_FALSE(warning.empty());

    engine.reset();
    engine = make_engine();

    EXPECT_EQ(engine->list_sources()[0].warning, warning);
}

// ── Websites ─────────────────────────────────────────────────────────────────

TEST_F(EngineTest, CrawlsAWebsiteInTheBackground) {
    const Source site = engine->add_website("", "https://docs.example.org/guide/", 10);
    EXPECT_EQ(site.name, "docs.example.org");
    engine->wait_idle();

    const auto sources = engine->list_sources();
    EXPECT_EQ(sources[0].status, SourceStatus::ready);
    EXPECT_EQ(sources[0].document_count, 2u);

    const auto response = engine->search(query("trie"));
    ASSERT_EQ(response.results.size(), 1u);
    EXPECT_EQ(response.results[0].location.type, "web");
    EXPECT_EQ(response.results[0].location.url, "https://docs.example.org/guide/tries");
}

TEST_F(EngineTest, RespectsTheWebsitePageLimit) {
    engine->add_website("", "https://docs.example.org/guide/", 1);
    engine->wait_idle();

    EXPECT_EQ(engine->list_sources()[0].document_count, 1u);
}

TEST_F(EngineTest, AFailedCrawlSaysWhy) {
    engine->add_website("", "https://unreachable.example.org/", 5);
    engine->wait_idle();

    const auto sources = engine->list_sources();
    EXPECT_EQ(sources[0].status, SourceStatus::failed);
    EXPECT_EQ(sources[0].error, "Could not connect to the site.");
}

TEST_F(EngineTest, RejectsBadWebsites) {
    for (const auto& [url, pages] : std::vector<std::pair<std::string, int>>{
             {"ftp://files.example.org/", 10}, {"not a url", 10}, {"https://", 10}, {"https://ok.example.org/", 0},
             {"https://ok.example.org/", 501}}) {
        try {
            (void)engine->add_website("", url, pages);
            FAIL() << "expected an error for " << url;
        } catch (const EngineError& e) {
            EXPECT_EQ(e.status(), 400) << url;
        }
    }
}

TEST(EngineWithoutCrawler, WebsitesAreNotAvailable) {
    TempDir dir;
    Engine engine(EngineOptions{.data_dir = dir.path(), .crawl = {}, .bm25 = {}, .folders = {}});

    try {
        (void)engine.add_website("", "https://example.org/", 5);
        FAIL() << "expected an error";
    } catch (const EngineError& e) {
        EXPECT_EQ(e.status(), 501);
    }
}

// ── Typos, "Did you mean", suggestions ───────────────────────────────────────

TEST_F(EngineTest, FindsWordsDespiteTyposAndSuggestTheCorrection) {
    upload_notes();
    engine->wait_idle();

    const auto response = engine->search(query("binarry serch"));

    ASSERT_EQ(response.total, 1u);
    EXPECT_EQ(response.results[0].title, "notes");
    EXPECT_EQ(response.did_you_mean, "binary search");
    // The corrected words are highlighted in the snippet.
    EXPECT_FALSE(response.results[0].highlights.empty());
}

TEST_F(EngineTest, CorrectionsUseTheSpellingFromTheDocuments) {
    upload_notes();
    engine->wait_idle();

    // "sehr" is "seher" with one letter missing; the note wrote it "şəhər".
    EXPECT_EQ(engine->search(query("sehr")).did_you_mean, "şəhər");
}

TEST_F(EngineTest, SwappedLettersCountAsOneTypo) {
    upload_notes();
    engine->wait_idle();

    // "sehre" has e and r swapped. Plain Levenshtein counted that as 2 edits,
    // too many for a 5-letter word (1 typo allowed); Damerau-Levenshtein
    // counts the swap as one, so the note is found.
    const auto response = engine->search(query("sehre"));

    EXPECT_EQ(response.total, 1u);
    EXPECT_EQ(response.did_you_mean, "şəhər");
}

TEST_F(EngineTest, ExactWordsGiveNoDidYouMean) {
    upload_notes();
    engine->wait_idle();

    EXPECT_EQ(engine->search(query("binary search")).did_you_mean, std::nullopt);
    // Typing without Azerbaijani letters is not a typo: folding handles it.
    EXPECT_EQ(engine->search(query("seher")).did_you_mean, std::nullopt);
}

TEST_F(EngineTest, ExactMatchesBeatTypoMatches) {
    engine->add_upload("t", SourceKind::files, "",
                       {{.path = "a.txt", .bytes = "binary"}, {.path = "b.txt", .bytes = "binry"}});
    engine->wait_idle();
    SearchRequest request = query("binary");
    request.explain = true;

    const auto response = engine->search(request);

    // "binary" exists, so "binry" (1 edit away) is not even searched.
    // (Words chosen with different stems: "range" and "rang" would share
    // the stem "rang" and find each other as forms of one word.)
    ASSERT_EQ(response.total, 1u);
    EXPECT_EQ(response.results[0].title, "a");
}

TEST_F(EngineTest, TypoMatchesShowUpInTheExplanation) {
    upload_notes();
    engine->wait_idle();
    SearchRequest request = query("binarry");
    request.explain = true;

    const auto response = engine->search(request);

    ASSERT_EQ(response.results.size(), 1u);
    ASSERT_EQ(response.results[0].explanation.size(), 1u);
    EXPECT_EQ(response.results[0].explanation[0].label, "BM25: 'binary (for binarry)'");
    EXPECT_NE(response.results[0].explanation[0].detail.find("weight=0.50"), std::string::npos);
}

TEST_F(EngineTest, ShortWordsAreNotGuessed) {
    upload_notes();
    engine->wait_idle();
    // "rn" is 2 letters: no typos allowed, so nothing is found.
    EXPECT_EQ(engine->search(query("rn")).total, 0u);
}

TEST_F(EngineTest, SuggestsCompletionsOfTheLastWord) {
    upload_notes();
    engine->add_upload("more", SourceKind::files, "",
                       {{.path = "x.txt", .bytes = "search engines search fast"}, {.path = "y.txt", .bytes = "searching"}});
    engine->wait_idle();

    EXPECT_EQ(engine->suggest("sea", 5), (std::vector<std::string>{"search", "searching"}));
    EXPECT_EQ(engine->suggest("Binary sea", 5), (std::vector<std::string>{"binary search", "binary searching"}));
    EXPECT_EQ(engine->suggest("sea", 1), (std::vector<std::string>{"search"}));
    // Completed words are shown as written in the documents.
    EXPECT_EQ(engine->suggest("seh", 5), (std::vector<std::string>{"şəhər", "şəhərdir"}));
    // Nothing to complete after a space, or for unknown beginnings.
    EXPECT_TRUE(engine->suggest("binary ", 5).empty());
    EXPECT_TRUE(engine->suggest("zzz", 5).empty());
    EXPECT_TRUE(engine->suggest("", 5).empty());
}

TEST_F(EngineTest, SuggestionsFollowNewAndRemovedDocuments) {
    EXPECT_TRUE(engine->suggest("lat", 5).empty());

    const Source added = engine->add_upload("n", SourceKind::files, "", {{.path = "n.txt", .bytes = "lateral join"}});
    engine->wait_idle();
    EXPECT_EQ(engine->suggest("lat", 5), (std::vector<std::string>{"lateral"}));

    engine->remove(added.id);
    EXPECT_TRUE(engine->suggest("lat", 5).empty());
}

TEST_F(EngineTest, TheViewerMarksTypoMatchesToo) {
    upload_notes();
    engine->wait_idle();
    const std::string id = engine->search(query("binarry")).results[0].id;

    EXPECT_EQ(engine->document(id, "binarry").highlights.size(), 1u);
}
