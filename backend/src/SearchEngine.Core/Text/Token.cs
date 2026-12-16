namespace SearchEngine.Core.Text;

/// <summary>
/// One word found in a text.
/// </summary>
/// <param name="Term">
/// The normalized word that goes into the index, e.g. "seher" for "Şəhər".
/// Queries are normalized the same way, so they meet in the middle.
/// </param>
/// <param name="Position">
/// Word number in the text: 0 for the first word, 1 for the second, ...
/// Used later for phrase search ("binary search" = two words side by side).
/// </param>
/// <param name="Start">Index of the word's first character in the original text.</param>
/// <param name="Length">Number of characters the word takes in the original text.</param>
/// <remarks>
/// Start and Length point into the ORIGINAL text, not the normalized one, so
/// the UI can highlight exactly what the user wrote ("Şəhər", not "seher").
/// </remarks>
public readonly record struct Token(string Term, int Position, int Start, int Length)
{
    /// <summary>Index just after the word's last character (exclusive), like the API's highlight "end".</summary>
    public int End => Start + Length;
}
