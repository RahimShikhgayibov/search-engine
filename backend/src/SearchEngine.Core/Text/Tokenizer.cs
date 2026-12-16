using System.Globalization;

namespace SearchEngine.Core.Text;

/// <summary>
/// Splits text into words (tokens). This is step 1 of every search:
/// documents are tokenized before indexing, queries before looking them up.
/// </summary>
/// <remarks>
/// <para>Rules:</para>
/// <list type="bullet">
///   <item>A word is a run of letters and digits: "BM25", "şəhər", "2026".</item>
///   <item>Everything else separates words: spaces, punctuation, hyphens,
///         apostrophes, emoji. "fuzzy-search" is two words.</item>
///   <item>Each word is folded by <see cref="TextNormalizer"/> ("Şəhər" -> "seher").</item>
/// </list>
/// <para>Example:</para>
/// <code>
///   "Bakı şəhəri, 2026!"
///    ^    ^       ^
///   Bakı   -> Term "baki",   Position 0, Start 0,  Length 4
///   şəhəri -> Term "seheri", Position 1, Start 5,  Length 6
///   2026   -> Term "2026",   Position 2, Start 13, Length 4
/// </code>
/// <para>
/// Known limits, on purpose for now: no stemming ("şəhəri" and "şəhər" are
/// different terms) and no stop words ("the", "və" are kept). Both are
/// ranking concerns and come in later steps.
/// </para>
/// </remarks>
public static class Tokenizer
{
    public static IReadOnlyList<Token> Tokenize(string text)
    {
        ArgumentNullException.ThrowIfNull(text);

        var tokens = new List<Token>();
        int position = 0;
        int i = 0;

        while (i < text.Length)
        {
            // Skip anything that can't start a word.
            if (!char.IsLetterOrDigit(text[i]))
            {
                i++;
                continue;
            }

            // Read the whole word: letters, digits, and the accent marks that
            // belong to them (when "ş" is written as "s" + a combining mark).
            int start = i;
            while (i < text.Length && (char.IsLetterOrDigit(text[i]) || IsCombiningMark(text[i])))
            {
                i++;
            }

            string term = TextNormalizer.Fold(text.AsSpan(start, i - start));
            tokens.Add(new Token(term, position, start, i - start));
            position++;
        }

        return tokens;
    }

    private static bool IsCombiningMark(char c)
    {
        UnicodeCategory category = CharUnicodeInfo.GetUnicodeCategory(c);
        return category is UnicodeCategory.NonSpacingMark or UnicodeCategory.SpacingCombiningMark;
    }
}
