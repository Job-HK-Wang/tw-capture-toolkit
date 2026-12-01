using System.Collections.Concurrent;
using System.Globalization;
using System.Net;
using System.Security.Cryptography;
using System.Text;
using Microsoft.AspNetCore.Http;

namespace SnowShotTranslation;

internal sealed class GoogleWeb : IDisposable
{
    private sealed record Page(string[] Links, DateTime Expires);
    private readonly ConcurrentDictionary<string, Page> pages = new();
    private readonly Action<string> open;
    private readonly Timer cleanup;

    internal GoogleWeb(Action<string> open)
    {
        this.open = open;
        cleanup = new Timer(_ =>
        {
            foreach (var entry in pages)
                if (entry.Value.Expires <= DateTime.UtcNow) pages.TryRemove(entry.Key, out var ignored);
        }, null, TimeSpan.FromMinutes(1), TimeSpan.FromMinutes(1));
    }

    internal string Open(string text, string source, string target, int port)
    {
        string prefix = "https://translate.google.com/?sl=" + Uri.EscapeDataString(source) +
                        "&tl=" + Uri.EscapeDataString(target) + "&op=translate&text=";
        var links = new List<string>();
        var part = new StringBuilder();
        int escapedLength = 0;
        foreach (var rune in text.EnumerateRunes())
        {
            string value = rune.ToString();
            int cost = Uri.EscapeDataString(value).Length;
            if (part.Length + value.Length > 5000 || escapedLength + cost > 5800)
            {
                links.Add(prefix + Uri.EscapeDataString(part.ToString()));
                part.Clear();
                escapedLength = 0;
            }
            part.Append(value);
            escapedLength += cost;
        }
        if (part.Length != 0) links.Add(prefix + Uri.EscapeDataString(part.ToString()));
        if (links.Count == 1 && links[0].Length <= 1700)
        {
            open(links[0]);
            return "已在預設瀏覽器開啟 Google 翻譯。";
        }
        // Give the shell a short URL. Long inputs stay in memory until the browser opens them.
        if (pages.Count >= 64) throw new IOException("Too many pending browser requests.");
        string id = Convert.ToHexString(RandomNumberGenerator.GetBytes(24));
        pages[id] = new Page(links.ToArray(), DateTime.UtcNow.AddMinutes(5));
        try { open($"http://127.0.0.1:{port}/read/{id}"); }
        catch { pages.TryRemove(id, out _); throw; }
        return links.Count == 1 ? "已在預設瀏覽器開啟 Google 翻譯。" : "文字較長，已在瀏覽器開啟分段翻譯連結。";
    }

    internal IResult Read(string id)
    {
        if (!pages.TryRemove(id, out var page) || page.Expires <= DateTime.UtcNow) return Results.NotFound();
        if (page.Links.Length == 1) return Results.Redirect(page.Links[0]);
        var html = new StringBuilder("<!doctype html><html lang='zh-Hant-TW'><meta charset='utf-8'><meta name='referrer' content='no-referrer'><title>Google 翻譯</title><h1>Google 翻譯</h1><p>文字較長，請依序開啟各段。</p><ol>");
        for (int i = 0; i < page.Links.Length; i++)
            html.Append($"<li><a target='_blank' rel='noopener noreferrer' href='{WebUtility.HtmlEncode(page.Links[i])}'>第 {i + 1} 段</a></li>");
        return Results.Content(html.Append("</ol></html>").ToString(), "text/html; charset=utf-8");
    }

    public void Dispose() => cleanup.Dispose();
}
