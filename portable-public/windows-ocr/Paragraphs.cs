using System;
using System.ComponentModel;
using System.Diagnostics;
using System.IO;
using System.Threading;

namespace SnowShot.WindowsOcr
{
    internal static class Paragraphs
    {
        // Paragraph layout is an independent operation. Forward only this operation to
        // the bundled upstream layout model, never a text recognition request.
        internal static byte[] Group(Image image, byte[] settings, CancellationToken cancellation)
        {
            var info = new ProcessStartInfo(Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "snow-paragraph-layout.exe"))
            {
                UseShellExecute = false, CreateNoWindow = true,
                RedirectStandardInput = true, RedirectStandardOutput = true
            };
            string path = Path.Combine(Path.GetTempPath(), "SnowShot-layout-" + Guid.NewGuid().ToString("N") + ".tmp");
            using (var slot = new FileStream(path, FileMode.CreateNew, FileAccess.ReadWrite, FileShare.Read | FileShare.Delete,
                                              4096, FileOptions.DeleteOnClose))
            using (var child = new Process { StartInfo = info })
            {
                slot.Write(image.Slot, 0, image.Slot.Length);
                slot.Flush();
                cancellation.ThrowIfCancellationRequested();
                child.Start();
                Action stop = () =>
                {
                    try
                    {
                        if (!child.HasExited)
                            child.Kill();
                    }
                    catch (InvalidOperationException) { }
                    // The worker can exit between HasExited and TerminateProcess.
                    catch (Win32Exception error) when (error.NativeErrorCode == 5 && child.HasExited) { }
                };
                using (cancellation.Register(stop))
                try
                {
                    using (var writer = new BinaryWriter(child.StandardInput.BaseStream))
                    using (var reader = new BinaryReader(child.StandardOutput.BaseStream))
                    {
                        ulong generation = BitConverter.ToUInt64(image.Submission, 0);
                        Action<Kind, Kind, ulong, byte[]> exchange = (send, receive, id, data) =>
                        {
                            Frame.Write(writer, send, id, data);
                            Frame reply = Frame.Read(reader);
                            if (reply.Kind != receive || reply.Id != id) throw new InvalidDataException("Unexpected layout response.");
                        };
                        exchange(Kind.Hello, Kind.Ready, 0, null);
                        exchange(Kind.AttachBuffer, Kind.BufferAttached, generation,
                            Frame.Pack(w => { Frame.Text(w, path); w.Write((ulong)slot.Length); }));
                        exchange(Kind.Submit, Kind.ImageConsumed, image.Token, image.Submission);
                        Frame.Write(writer, Kind.GroupParagraphs, image.Token, settings);
                        Frame grouped = Frame.Read(reader);
                        if (grouped.Kind != Kind.ParagraphsComplete || grouped.Id != image.Token)
                            throw new InvalidDataException("Invalid paragraph result.");
                        exchange(Kind.Shutdown, Kind.ShutdownAck, 0, null);
                        // Let an acknowledged shutdown complete. The finally block
                        // still cleans up a worker that does not exit on its own.
                        child.WaitForExit(1000);
                        return grouped.Data;
                    }
                }
                finally { stop(); }
            }
        }
    }
}
