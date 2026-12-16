using SearchEngine.Core.Text;

namespace SearchEngine.Core.Tests.Text;

public class TokenizerTests
{
    private static string[] Terms(string text) => Tokenizer.Tokenize(text).Select(t => t.Term).ToArray();

    [Fact]
    public void Splits_on_spaces_and_punctuation()
    {
        Assert.Equal(["binary", "search", "is", "fast"], Terms("Binary search, is... fast!"));
    }

    [Fact]
    public void Folds_every_word()
    {
        Assert.Equal(["baki", "seheri"], Terms("Bakı şəhəri"));
    }

    [Fact]
    public void Numbers_and_letters_together_stay_one_word()
    {
        Assert.Equal(["bm25", "uses", "k1", "2026"], Terms("BM25 uses k1 (2026)"));
    }

    [Fact]
    public void Hyphens_and_apostrophes_split_words()
    {
        Assert.Equal(["fuzzy", "search"], Terms("fuzzy-search"));
        Assert.Equal(["azerbaycan", "in"], Terms("Azərbaycan'ın"));
    }

    [Fact]
    public void Positions_count_words_from_zero()
    {
        var tokens = Tokenizer.Tokenize("one, two; three");

        Assert.Equal([0, 1, 2], tokens.Select(t => t.Position).ToArray());
    }

    [Fact]
    public void Start_and_length_point_into_the_original_text()
    {
        const string text = "Bakı şəhəri, 2026!";

        var tokens = Tokenizer.Tokenize(text);

        // The UI highlights the ORIGINAL spelling, so slicing the original
        // text with Start/Length must give back exactly what was written.
        Assert.Equal(["Bakı", "şəhəri", "2026"], tokens.Select(t => text[t.Start..t.End]).ToArray());
        Assert.Equal(5, tokens[1].Start);
        Assert.Equal(6, tokens[1].Length);
    }

    [Fact]
    public void Keeps_combining_accents_inside_the_word()
    {
        // "şəhər" written with "s" + combining cedilla instead of "ş".
        const string text = "şəhər";

        var token = Assert.Single(Tokenizer.Tokenize(text));

        Assert.Equal("seher", token.Term);
        Assert.Equal(text.Length, token.Length);
    }

    [Theory]
    [InlineData("")]
    [InlineData("   ")]
    [InlineData("... !!! ---")]
    [InlineData("🙂 🚀")]
    public void Returns_no_tokens_when_there_are_no_words(string text)
    {
        Assert.Empty(Tokenizer.Tokenize(text));
    }

    [Fact]
    public void Query_and_document_meet_in_the_middle()
    {
        // The whole point of folding: a query typed without Azerbaijani
        // letters finds the document written with them.
        string documentTerm = Tokenizer.Tokenize("Şəhər mərkəzi")[0].Term;
        string queryTerm = Tokenizer.Tokenize("seher")[0].Term;

        Assert.Equal(documentTerm, queryTerm);
    }

    [Fact]
    public void Rejects_null()
    {
        Assert.Throws<ArgumentNullException>(() => Tokenizer.Tokenize(null!));
    }
}
