using SearchEngine.Core.Text;

namespace SearchEngine.Core.Tests.Text;

public class TextNormalizerTests
{
    [Theory]
    [InlineData("şəhər", "seher")]
    [InlineData("Şəhər", "seher")]
    [InlineData("ŞƏHƏR", "seher")]
    [InlineData("ölkə", "olke")]
    [InlineData("Gümüş", "gumus")]
    [InlineData("çay", "cay")]
    [InlineData("dağ", "dag")]
    public void Folds_Azerbaijani_letters_to_plain_latin(string word, string expected)
    {
        Assert.Equal(expected, TextNormalizer.Fold(word));
    }

    [Theory]
    [InlineData("İldız", "ildiz")] // capital dotted İ
    [InlineData("ILDIZ", "ildiz")] // capital dotless I (Azerbaijani "ı")
    [InlineData("ıldız", "ildiz")] // small dotless ı
    [InlineData("Index", "index")] // English capital I
    public void Folds_every_kind_of_i_to_plain_i(string word, string expected)
    {
        Assert.Equal(expected, TextNormalizer.Fold(word));
    }

    [Fact]
    public void Gives_the_same_result_for_composed_and_decomposed_input()
    {
        string composed = "ş"; // one character
        string decomposed = "ş"; // "s" + combining cedilla

        Assert.Equal(TextNormalizer.Fold(composed), TextNormalizer.Fold(decomposed));
        Assert.Equal("s", TextNormalizer.Fold(decomposed));
    }

    [Theory]
    [InlineData("BM25", "bm25")]
    [InlineData("2026", "2026")]
    [InlineData("search", "search")]
    public void Lowercases_and_keeps_digits(string word, string expected)
    {
        Assert.Equal(expected, TextNormalizer.Fold(word));
    }

    [Fact]
    public void Folds_an_empty_word_to_empty()
    {
        Assert.Equal("", TextNormalizer.Fold(""));
    }
}
