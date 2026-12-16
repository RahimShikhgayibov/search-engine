using System.Globalization;
using System.Text;

namespace SearchEngine.Core.Text;

/// <summary>
/// Turns a word into its "search form": the form stored in the index and the
/// form a query is converted to before looking it up.
/// </summary>
/// <remarks>
/// <para>
/// Business reason: people often type Azerbaijani without its special
/// letters ("seher" for "şəhər", "olke" for "ölkə"), and English words come
/// in any case ("Index", "INDEX"). If the index stores "şəhər" and the user
/// types "seher", nothing matches. So both sides are folded to the same plain
/// form, and they meet in the middle:
/// </para>
/// <code>
///   "Şəhər" -> "seher"      "ÖLKƏ" -> "olke"      "İldız" -> "ildiz"
///   "Index" -> "index"      "BM25" -> "bm25"
/// </code>
/// <para>
/// This also removes Azerbaijani/Turkish's capital-I trap: in Azerbaijani,
/// "I" is the capital of "ı" (dotless) and "İ" the capital of "i". Folding
/// all of them to "i" makes the trap irrelevant.
/// </para>
/// <para>
/// What we give up: "şəhər" and "seher" become the same term. For a personal
/// search engine that is the right trade. Ranking can still prefer exact
/// spelling later, by comparing the original text.
/// </para>
/// </remarks>
public static class TextNormalizer
{
    /// <summary>Folds one word. See the class remarks for the rules.</summary>
    public static string Fold(ReadOnlySpan<char> word)
    {
        // Step 1: decompose. Unicode can write "ş" as one character, or as
        // "s" + a combining cedilla. FormD always uses the second, split form,
        // so the accent becomes its own character we can drop.
        //   "ş" -> "s" + "̧"   "ö" -> "o" + "̈"   "İ" -> "I" + "̇"
        string decomposed = word.ToString().Normalize(NormalizationForm.FormD);

        var folded = new StringBuilder(decomposed.Length);
        foreach (char c in decomposed)
        {
            // Step 2: drop the accents (combining marks) split off in step 1.
            if (CharUnicodeInfo.GetUnicodeCategory(c) == UnicodeCategory.NonSpacingMark)
            {
                continue;
            }

            // Step 3: map what decomposition can't, and lowercase the rest.
            folded.Append(FoldLetter(c));
        }

        return folded.ToString();
    }

    private static char FoldLetter(char c) => c switch
    {
        // "ə" is a letter of its own in Unicode (not "e" + an accent),
        // so decomposition leaves it alone. Map it by hand.
        'ə' or 'Ə' => 'e',
        // Dotless "ı". (Its capital "I" is handled by ToLowerInvariant below.)
        'ı' => 'i',
        // Invariant = the same result on every machine, whatever its
        // language settings. ToLower() would follow the server's culture:
        // on a Turkish/Azerbaijani server "I" would become "ı", elsewhere "i".
        _ => char.ToLowerInvariant(c),
    };
}
