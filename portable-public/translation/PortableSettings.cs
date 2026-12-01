using System.Security.Cryptography;
using System.Text.Json;
using System.Text.Json.Nodes;

namespace SnowShotTranslation;

internal sealed class PortableSettings
{
    private readonly string path;
    private readonly JsonObject document;
    private readonly JsonObject google;
    private readonly JsonObject ollama;

    private PortableSettings(string path, JsonObject document)
    {
        this.path = path;
        this.document = document;
        // Snow Shot 1.6.5 treats a config without a schema version as corrupt.
        Section(document, "storage")["schema_version"] ??= 11;
        var api = Section(document, "api_configuration");
        api["text_translation"] ??= new JsonArray();
        var providers = api["text_translation"]!.AsArray();
        google = Provider(providers, Program.GoogleId, "Google 翻譯（網頁）");
        ollama = Provider(providers, Program.OllamaId, "Ollama（本機翻譯）");
        GoogleKey = Key(google);
        OllamaKey = Key(ollama);
        if (OllamaKey == GoogleKey)
            ollama["api_key"] = OllamaKey = NewKey();

        Section(document, "interface")["language"] ??= "zh_TW";
        Section(document, "updates")["mode"] ??= "manual";
        var launcher = Section(document, "floating_toolbar");
        launcher["enabled"] ??= true;
        launcher["mode"] ??= "toolbar";
        launcher["opacity"] ??= 50;
        launcher["hide_during_capture"] ??= true;
        var translation = Section(document, "screenshot_translation");
        translation["model"] ??= $"translation:{Program.GoogleId}";
        translation["target_language"] ??= "zh-Hant";
    }

    internal string GoogleKey { get; }
    internal string OllamaKey { get; }

    internal static PortableSettings Load(string path)
    {
        var config = File.Exists(path) ? JsonNode.Parse(File.ReadAllText(path))!.AsObject() : new JsonObject();
        return new PortableSettings(path, config);
    }

    internal void Save(int port)
    {
        var query = Uri.TryCreate(ollama["endpoint"]?.GetValue<string>(), UriKind.Absolute, out var old)
            && !string.IsNullOrEmpty(old.Query) ? old.Query : "?model=mistral%3Alatest";
        google["endpoint"] = $"http://127.0.0.1:{port}/google";
        ollama["endpoint"] = $"http://127.0.0.1:{port}/ollama{query}";
        Directory.CreateDirectory(Path.GetDirectoryName(path)!);
        string temporary = $"{path}.{Guid.NewGuid():N}.tmp";
        try
        {
            File.WriteAllText(temporary, document.ToJsonString(new JsonSerializerOptions { WriteIndented = true }));
            File.Move(temporary, path, overwrite: true);
        }
        finally { File.Delete(temporary); }
    }

    private static JsonObject Section(JsonObject parent, string name)
    {
        parent[name] ??= new JsonObject();
        return parent[name]!.AsObject();
    }

    private static JsonObject Provider(JsonArray providers, string id, string name)
    {
        var existing = providers.OfType<JsonObject>().SingleOrDefault(item => item["id"]?.GetValue<string>() == id);
        if (existing is not null)
            return existing;
        var provider = new JsonObject
        {
            ["id"] = id, ["name"] = name, ["provider"] = "deeplx", ["application_id"] = "", ["concurrency"] = 1
        };
        providers.Add(provider);
        return provider;
    }

    private static string Key(JsonObject provider)
    {
        var key = provider["api_key"]?.GetValue<string>();
        if (key is not null && key.Length >= 32)
            return key;
        key = NewKey();
        provider["api_key"] = key;
        return key;
    }

    private static string NewKey() => Convert.ToHexString(RandomNumberGenerator.GetBytes(32));
}
