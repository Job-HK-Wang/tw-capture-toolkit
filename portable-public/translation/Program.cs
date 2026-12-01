using System.Diagnostics;
using System.Net;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;
using System.Text.Json;
using Microsoft.AspNetCore.Builder;
using Microsoft.AspNetCore.Hosting;
using Microsoft.AspNetCore.Http;
using Microsoft.Extensions.Logging;

namespace SnowShotTranslation;

internal static class Program
{
    internal const string GoogleId = "a187ea35-6948-4545-bc9c-d785e8c431a7";
    internal const string OllamaId = "9b7992ec-4f30-4ef1-8faa-afbdb9e7a77f";

    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    private static extern int MessageBox(IntPtr owner, string text, string title, uint flags);

    private static async Task<int> Main(string[] args)
    {
        try
        {
            string root = Path.GetDirectoryName(Environment.ProcessPath!)!;
            string executable = Path.Combine(root, "bin", "snow_shot.exe");
            string config = Path.Combine(root, "bin", "portable", "config.json");
            var name = Convert.ToHexString(SHA256.HashData(Encoding.UTF8.GetBytes(root.ToUpperInvariant())))[..20];
            using var ready = new EventWaitHandle(false, EventResetMode.ManualReset,
                                                  @"Local\SnowShotTranslationReady-" + name);
            using var singleton = new Mutex(false, @"Local\SnowShotTranslation-" + name, out bool first);
            if (!first)
            {
                if (!ready.WaitOne(TimeSpan.FromSeconds(15)))
                    throw new InvalidOperationException("本機翻譯服務尚未完成啟動。");
                using var forwarded = Launch(executable, args);
                return 0;
            }
            var settings = PortableSettings.Load(config);
            using var google = new GoogleWeb(url => Process.Start(new ProcessStartInfo(url) { UseShellExecute = true })?.Dispose());
            using var ollama = new OllamaTranslation();
            await using var server = CreateServer(0, settings.GoogleKey, settings.OllamaKey, google, ollama);
            await server.StartAsync();
            try
            {
                settings.Save(new Uri(server.Urls.Single()).Port);
                ready.Set();
                using var launched = Launch(executable, args);
                await launched.WaitForExitAsync();
                // A second Snow Shot launch can forward to an instance already in its tray.
                // Keep the provider available while this portable copy is still running.
                while (IsRunning(executable)) await Task.Delay(750);
            }
            finally { ready.Reset(); await server.StopAsync(); }
            return 0;
        }
        catch (Exception ex)
        {
            MessageBox(IntPtr.Zero, "無法啟動翻譯版 Snow Shot。\n" + ex.GetBaseException().Message, "Snow Shot 翻譯", 0x10);
            return 1;
        }
    }

    private static Process Launch(string exe, string[] args)
    {
        var start = new ProcessStartInfo(exe) { UseShellExecute = false, WorkingDirectory = Path.GetDirectoryName(exe)! };
        foreach (string arg in args) start.ArgumentList.Add(arg);
        return Process.Start(start) ?? throw new InvalidOperationException("無法啟動 Snow Shot。");
    }

    private static bool IsRunning(string exe)
    {
        bool running = false;
        foreach (var p in Process.GetProcessesByName("snow_shot"))
        {
            using (p)
            try { running |= string.Equals(p.MainModule?.FileName, exe, StringComparison.OrdinalIgnoreCase); }
            catch (Exception ex) when (ex is InvalidOperationException or System.ComponentModel.Win32Exception) { }
        }
        return running;
    }

    internal static WebApplication CreateServer(int port, string googleKey, string ollamaKey,
                                                GoogleWeb google, OllamaTranslation ollama)
    {
        var builder = WebApplication.CreateSlimBuilder(new WebApplicationOptions { Args = Array.Empty<string>() });
        builder.Configuration.Sources.Clear();
        builder.Logging.ClearProviders(); // No text, requests, or browser handoff links are logged.
        builder.WebHost.ConfigureKestrel(k =>
        {
            k.Listen(IPAddress.Loopback, port);
            k.AddServerHeader = false;
            k.Limits.MaxRequestBodySize = 128 * 1024;
            k.Limits.MaxConcurrentConnections = 24;
            k.Limits.RequestHeadersTimeout = TimeSpan.FromSeconds(8);
        });
        var app = builder.Build();
        app.Use(async (ctx, next) =>
        {
            if (ctx.Request.Host.Host != "127.0.0.1" || ctx.Request.Host.Port != ctx.Connection.LocalPort)
            { ctx.Response.StatusCode = 403; return; }
            ctx.Response.Headers.CacheControl = "no-store";
            ctx.Response.Headers["Referrer-Policy"] = "no-referrer";
            ctx.Response.Headers["X-Content-Type-Options"] = "nosniff";
            await next();
        });
        app.MapGet("/read/{id}", (string id) => google.Read(id));
        app.MapPost("/{provider}", async (string provider, HttpContext ctx) =>
        {
            if (provider is not ("google" or "ollama")) return Results.NotFound();
            string key = provider == "google" ? googleKey : ollamaKey;
            var actual = Encoding.UTF8.GetBytes(ctx.Request.Headers.Authorization.ToString());
            if (ctx.Request.Headers.ContainsKey("Origin") || !CryptographicOperations.FixedTimeEquals(
                actual, Encoding.UTF8.GetBytes("Bearer " + key))) return Results.StatusCode(403);
            if (!ctx.Request.HasJsonContentType()) return Results.StatusCode(415);
            try
            {
                using var doc = await JsonDocument.ParseAsync(ctx.Request.Body, cancellationToken: ctx.RequestAborted);
                var body = doc.RootElement;
                string text = body.GetProperty("text").GetString() ?? "";
                string source = Languages.Code(body.GetProperty("source_lang").GetString(), true);
                string target = Languages.Code(body.GetProperty("target_lang").GetString(), false);
                if (string.IsNullOrWhiteSpace(text)) return Results.BadRequest();
                string result = provider == "google"
                    ? google.Open(text, source, target, ctx.Connection.LocalPort)
                    : await ollama.Translate(text, source, target, ctx.Request.Query["model"].ToString(), ctx.RequestAborted);
                return Results.Json(new { code = 200, data = result });
            }
            catch (OperationCanceledException) { return Results.StatusCode(408); }
            catch (Exception ex) when (ex is JsonException or InvalidOperationException or KeyNotFoundException or ArgumentException)
            { return Results.Json(new { code = 400, message = "翻譯要求無效，請檢查文字、語言或本機模型設定。" }, statusCode: 400); }
            catch (Exception ex) when (ex is HttpRequestException or IOException or System.ComponentModel.Win32Exception)
            { return Results.Json(new { code = 503, message = provider == "ollama" ? "本機 Ollama 無法完成翻譯，請確認服務與模型可用，再重試或縮短文字。" : "無法開啟預設瀏覽器。" }, statusCode: 503); }
        });
        return app;
    }
}

internal static class Languages
{
    private static readonly string[] Codes = ["ar","de","en","es","fr","hi","id","it","ja","ko","ms","pt","ru","th","tr","vi"];
    internal static string Code(string? raw, bool source) => raw?.ToUpperInvariant() switch
    {
        "AUTO" when source => "auto",
        "ZH" when source => "zh",
        "ZH-HANT" => "zh-TW",
        "ZH-HANS" => "zh-CN",
        _ => Codes.FirstOrDefault(s => s.Equals(raw, StringComparison.OrdinalIgnoreCase))
             ?? throw new ArgumentException("Unsupported language")
    };
}
