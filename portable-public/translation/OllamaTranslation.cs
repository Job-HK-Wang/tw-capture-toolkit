using System.Globalization;
using System.Net.Http.Json;
using System.Text;
using System.Text.Json;
using System.Text.RegularExpressions;

namespace SnowShotTranslation;

internal sealed class OllamaTranslation : IDisposable
{
    private readonly HttpClient client;
    internal OllamaTranslation(HttpMessageHandler? handler = null)
    {
        client = new HttpClient(handler ?? new HttpClientHandler { UseProxy = false, AllowAutoRedirect = false })
        {
            BaseAddress = new Uri("http://127.0.0.1:11434/"), Timeout = TimeSpan.FromSeconds(108)
        };
    }

    private static string LanguageName(string code) => code switch
    {
        "auto" => "the detected source language", "zh-TW" => "Traditional Chinese as written in Taiwan",
        "zh-CN" => "Simplified Chinese", _ => CultureInfo.GetCultureInfo(code).EnglishName
    };

    internal async Task<string> Translate(string text, string source, string target, string model, CancellationToken token)
    {
        if (model.Length == 0) model = "mistral:latest";
        if (!Regex.IsMatch(model, @"\A[a-zA-Z0-9][a-zA-Z0-9._:/-]{0,119}\z") ||
            model.EndsWith("-cloud", StringComparison.OrdinalIgnoreCase) || model.EndsWith(":cloud", StringComparison.OrdinalIgnoreCase))
            throw new ArgumentException("A local model is required.");
        using var deadline = CancellationTokenSource.CreateLinkedTokenSource(token);
        deadline.CancelAfter(TimeSpan.FromSeconds(110));
        token = deadline.Token;
        using var info = await Post("api/show", new { model }, token);
        if (!info.RootElement.TryGetProperty("details", out var details) ||
            !details.TryGetProperty("format", out var format) || format.GetString() != "gguf" ||
            NonEmpty(info.RootElement, "remote_host") || NonEmpty(info.RootElement, "remote_model"))
            throw new ArgumentException("Select an installed local GGUF model.");

        var output = new List<string>();
        foreach (string section in Split(text))
        {
            string prompt = $"Translate the text below from {LanguageName(source)} into {LanguageName(target)}. " +
                "Output the translation in the translation field. No pinyin, notes or commentary. Preserve numbers, units and line breaks.\nText: " + section;
            var request = new
            {
                model, stream = false,
                format = new { type = "object", properties = new { translation = new { type = "string" } }, required = new[] { "translation" } },
                messages = new[] { new { role = "user", content = prompt } },
                options = new { temperature = 0, num_ctx = 4096, num_predict = 1600 }
            };
            using var result = await Post("api/chat", request, token);
            if (NonEmpty(result.RootElement, "error") ||
                result.RootElement.TryGetProperty("done_reason", out var reason) && reason.GetString() == "length")
                throw new IOException("Incomplete local translation.");
            using var translated = JsonDocument.Parse(result.RootElement.GetProperty("message").GetProperty("content").GetString()!);
            string? value = translated.RootElement.GetProperty("translation").GetString();
            if (string.IsNullOrWhiteSpace(value)) throw new IOException("Empty local translation.");
            output.Add(value.Trim());
        }
        return string.Join("\n", output);
    }

    private static bool NonEmpty(JsonElement e, string key) => e.TryGetProperty(key, out var v) && !string.IsNullOrEmpty(v.ToString());

    private async Task<JsonDocument> Post(string path, object data, CancellationToken token)
    {
        using var response = await client.PostAsJsonAsync(path, data, token);
        response.EnsureSuccessStatusCode();
        using var stream = await response.Content.ReadAsStreamAsync(token);
        return await JsonDocument.ParseAsync(stream, cancellationToken: token);
    }

    private static IEnumerable<string> Split(string input)
    {
        while (input.Length > 1200)
        {
            int end = input.LastIndexOfAny(['\n', '。', '！', '？', '.', '!', '?', ' '], 1199, 600) + 1;
            if (end == 0) end = char.IsHighSurrogate(input[1199]) ? 1199 : 1200;
            yield return input[..end];
            input = input[end..];
        }
        if (!string.IsNullOrWhiteSpace(input)) yield return input;
    }

    public void Dispose() => client.Dispose();
}
