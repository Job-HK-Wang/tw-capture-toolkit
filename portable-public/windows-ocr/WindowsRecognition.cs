using System;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices.WindowsRuntime;
using System.Text.RegularExpressions;
using System.Threading;
using System.Threading.Tasks;
using Windows.Graphics.Imaging;
using Windows.Media.Ocr;

namespace SnowShot.WindowsOcr
{
    internal sealed class Image
    {
        internal const int MaxPixels = 3840 * 2160;
        internal const int Header = 32;
        internal int Width, Height;
        internal byte[] Slot;
        internal ulong Token;
        internal byte[] Submission;
    }

    internal static class WindowsRecognition
    {
        internal static OcrEngine Create()
        {
            var languages = OcrEngine.AvailableRecognizerLanguages;
            var chinese = languages.FirstOrDefault(l => l.LanguageTag.StartsWith("zh-Hant", StringComparison.OrdinalIgnoreCase)
                                                     || l.LanguageTag.Equals("zh-TW", StringComparison.OrdinalIgnoreCase));
            return (chinese == null ? null : OcrEngine.TryCreateFromLanguage(chinese))
                ?? OcrEngine.TryCreateFromUserProfileLanguages()
                ?? languages.Select(OcrEngine.TryCreateFromLanguage).FirstOrDefault(e => e != null);
        }

        internal static async Task<byte[]> Run(OcrEngine engine, Image image, CancellationToken cancellation)
        {
            if (engine == null) throw new InvalidOperationException("No Windows OCR language is installed.");
            // Gray8 is a supported OCR input. Composite transparent RGBA pixels on white.
            double scale = Math.Min(1.0, (double)OcrEngine.MaxImageDimension / Math.Max(image.Width, image.Height));
            int width = Math.Max(1, (int)Math.Round(image.Width * scale));
            int height = Math.Max(1, (int)Math.Round(image.Height * scale));
            byte[] gray = new byte[width * height];
            for (int y = 0; y < height; y++)
            {
                cancellation.ThrowIfCancellationRequested();
                int row = Image.Header + (int)((long)y * image.Height / height) * image.Width * 4;
                for (int x = 0; x < width; x++)
                {
                    int i = row + (int)((long)x * image.Width / width) * 4;
                    byte[] p = image.Slot;
                    int luminance = (77 * p[i] + 150 * p[i + 1] + 29 * p[i + 2] + 128) >> 8;
                    gray[y * width + x] = (byte)((luminance * p[i + 3] + 255 * (255 - p[i + 3]) + 127) / 255);
                }
            }
            using (var bitmap = SoftwareBitmap.CreateCopyFromBuffer(gray.AsBuffer(), BitmapPixelFormat.Gray8, width, height))
            {
                OcrResult result = await engine.RecognizeAsync(bitmap).AsTask(cancellation).ConfigureAwait(false);
                var lines = result.Lines.Where(l => l.Words.Count != 0 && !String.IsNullOrWhiteSpace(l.Text)).ToList();
                double angle = (result.TextAngle ?? 0) * Math.PI / 180.0;
                double cos = Math.Cos(angle), sin = Math.Sin(angle);
                return Frame.Pack(w =>
                {
                    w.Write((byte)1);
                    Frame.Text(w, "");
                    w.Write((uint)lines.Count);
                    foreach (OcrLine line in lines)
                    {
                        var words = line.Words;
                        double left = words.Min(word => word.BoundingRect.Left);
                        double top = words.Min(word => word.BoundingRect.Top);
                        double right = words.Max(word => word.BoundingRect.Right);
                        double bottom = words.Max(word => word.BoundingRect.Bottom);
                        string text = Regex.Replace(line.Text, @"(?<=[\u3400-\u9fff]) +(?=[\u3400-\u9fff])", "");
                        Frame.Text(w, text);
                        w.Write(float.NaN); // Windows does not return confidence; Qt exports an unknown score as JSON null.
                        foreach (var point in new[] { (left, top), (right, top), (right, bottom), (left, bottom) })
                        {
                            double dx = point.Item1 - width / 2.0, dy = point.Item2 - height / 2.0;
                            double x = (dx * cos - dy * sin + width / 2.0) * image.Width / width;
                            double y = (dx * sin + dy * cos + height / 2.0) * image.Height / height;
                            w.Write((float)Math.Max(0, Math.Min(image.Width, x)));
                            w.Write((float)Math.Max(0, Math.Min(image.Height, y)));
                        }
                    }
                });
            }
        }
    }
}
