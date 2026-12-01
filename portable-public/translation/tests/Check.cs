using System.Diagnostics;
using System.Net;
using System.Net.Http.Headers;
using System.Net.Http.Json;
using System.Runtime.InteropServices;
using System.Text.Json;
using Microsoft.AspNetCore.Builder;
using SnowShotTranslation;

var opened = new List<Uri>();
using var google = new GoogleWeb(s => opened.Add(new Uri(s)));
using var ollama = new OllamaTranslation();
string googleKey = Guid.NewGuid().ToString("N"), offlineKey = Guid.NewGuid().ToString("N");
await using var host = SnowShotTranslation.Program.CreateServer(0, googleKey, offlineKey, google, ollama);
await host.StartAsync();
using var http = new HttpClient(new HttpClientHandler { UseProxy = false, AllowAutoRedirect = false })
    { BaseAddress = new Uri(host.Urls.Single()), Timeout = TimeSpan.FromSeconds(118) };
async Task<HttpResponseMessage> Post(string path, string key, string text)
{
    using var request = new HttpRequestMessage(HttpMethod.Post, path);
    request.Headers.Authorization = new AuthenticationHeaderValue("Bearer", key);
    request.Content = JsonContent.Create(new { text, source_lang = "AUTO", target_lang = "ZH-HANT" });
    return await http.SendAsync(request);
}
void Check(bool ok, string test)
{
    if (!ok) throw new Exception(test);
    Console.WriteLine("PASS " + test);
}
if (args.Length is < 1 or > 2)
    throw new ArgumentException("Pass the expected runtime patch version and optionally the packaged Translation.dll.");
if (args.Length == 2)
{
    string loaded = typeof(GoogleWeb).Assembly.Location;
    byte[] packagedHash = System.Security.Cryptography.SHA256.HashData(File.ReadAllBytes(args[1]));
    byte[] loadedHash = System.Security.Cryptography.SHA256.HashData(File.ReadAllBytes(loaded));
    Check(packagedHash.SequenceEqual(loadedHash), "Loaded Translation.dll matches the packaged SHA-256");
    Console.WriteLine(loaded);
}
string expectedRuntime = args[0];
Check(RuntimeInformation.FrameworkDescription == ".NET " + expectedRuntime, "Core runtime patch");
string? aspNetVersion = FileVersionInfo.GetVersionInfo(typeof(WebApplication).Assembly.Location).ProductVersion;
Check(aspNetVersion?.Split('+')[0] == expectedRuntime, "ASP.NET Core runtime patch");
string sample = "A+B & C? 100% # 單位\r\n下一行";
using var forbidden = await Post("/google", offlineKey, sample);
Check(forbidden.StatusCode == HttpStatusCode.Forbidden && opened.Count == 0, "Wrong credential cannot open a browser");
using var web = await Post("/google", googleKey, sample);
var url = opened.Single();
Check(web.IsSuccessStatusCode && url.Scheme == "https" && url.Host == "translate.google.com" &&
    url.Query.Contains("sl=auto&tl=zh-TW&") && Uri.UnescapeDataString(url.Query.Split("&text=")[1]) == sample,
    "Google web destination, languages, special characters, and paragraphs");
using var longWeb = await Post("/google", googleKey, new string('字', 4000));
using var page = await http.GetAsync(opened.Last());
string menu = await page.Content.ReadAsStringAsync();
Check(menu.Contains("第 2 段") && menu.Contains("https://translate.google.com/") &&
    (await http.GetAsync(opened.Last())).StatusCode == HttpStatusCode.NotFound, "One-time browser handoff for long text");
using var offline = await Post("/ollama?model=mistral%3Alatest", offlineKey, "Please save the file to the local folder.");
var result = JsonDocument.Parse(await offline.Content.ReadAsStringAsync()).RootElement;
Check(offline.IsSuccessStatusCode && result.GetProperty("code").GetInt32() == 200, "Real local Ollama response");
string translation = result.GetProperty("data").GetString()!;
Check(translation.Any(ch => ch >= '一' && ch <= '鿿') && opened.Count == 2, "Offline translation opens no Google page");
Console.WriteLine(translation);
using var missing = await Post("/ollama?model=snowshot-test-missing:latest", offlineKey, "Hello");
using var error = JsonDocument.Parse(await missing.Content.ReadAsStringAsync());
Check(!missing.IsSuccessStatusCode &&
    error.RootElement.GetProperty("message").GetString()!.Contains("本機 Ollama") &&
    opened.Count == 2, "Missing offline model returns a localized error without online fallback");
await host.StopAsync();

using var disconnected = new OllamaTranslation(new DisconnectedOllama());
await using var disconnectedHost =
    SnowShotTranslation.Program.CreateServer(0, googleKey, offlineKey, google, disconnected);
await disconnectedHost.StartAsync();
using var request = new HttpRequestMessage(HttpMethod.Post, new Uri(new Uri(disconnectedHost.Urls.Single()), "/ollama"));
request.Headers.Authorization = new AuthenticationHeaderValue("Bearer", offlineKey);
request.Content = JsonContent.Create(new { text = "Hello", source_lang = "EN", target_lang = "ZH-HANT" });
using var disconnectedResponse = await http.SendAsync(request);
using var disconnectedError = JsonDocument.Parse(await disconnectedResponse.Content.ReadAsStringAsync());
Check(disconnectedResponse.StatusCode == HttpStatusCode.ServiceUnavailable &&
    disconnectedError.RootElement.GetProperty("message").GetString()!.Contains("本機 Ollama") &&
    opened.Count == 2, "Unavailable Ollama returns a localized error without opening Google");
await disconnectedHost.StopAsync();

sealed class DisconnectedOllama : HttpMessageHandler
{
    protected override Task<HttpResponseMessage> SendAsync(
        HttpRequestMessage request, CancellationToken cancellationToken) =>
        Task.FromException<HttpResponseMessage>(new HttpRequestException("Ollama is unavailable."));
}
