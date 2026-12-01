using System;
using System.IO;
using System.IO.MemoryMappedFiles;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Threading;
using System.Threading.Tasks;
using Microsoft.Win32.SafeHandles;
using Windows.Media.Ocr;

[assembly: AssemblyTitle("Snow Shot Windows OCR adapter")]
[assembly: AssemblyDescription("Local integration with Windows.Media.Ocr for Snow Shot 1.6.5")]
[assembly: AssemblyVersion("1.0.0.0")]

namespace SnowShot.WindowsOcr
{
    internal sealed class Worker : IDisposable
    {
        [DllImport("kernel32.dll")]
        static extern IntPtr GetStdHandle(int id);

        // QProcess supplies redirected Win32 pipes. FileStream reads the pipe directly,
        // without the console-specific wait used by .NET Framework's Console stream.
        static FileStream OpenPipe(int handle, FileAccess access)
        {
            return new FileStream(new SafeFileHandle(GetStdHandle(handle), false), access, 8192, false);
        }
        readonly BinaryWriter output = new BinaryWriter(OpenPipe(-11, FileAccess.Write));
        readonly object gate = new object();
        MemoryMappedFile map;
        ulong generation, lastSequence, active;
        long capacity;
        Image staged;
        OcrEngine engine;
        CancellationTokenSource current;
        Task work = Task.CompletedTask;

        [MTAThread]
        static int Main()
        {
            try
            {
                using (var worker = new Worker())
                using (var input = new BinaryReader(OpenPipe(-10, FileAccess.Read)))
                {
                    Frame hello = Frame.Read(input);
                    if (hello.Kind != Kind.Hello || hello.Id != 0 || hello.Data.Length != 0)
                        throw new InvalidDataException("Expected Snow Shot handshake.");
                    worker.Send(Kind.Ready, 0, Frame.Pack(w =>
                    {
                        w.Write((byte)1); Frame.Text(w, "Windows.Media.Ocr"); Frame.Text(w, "1.5.1"); w.Write(8u);
                    }));
                    while (worker.Handle(Frame.Read(input))) { }
                }
                return 0;
            }
            catch (EndOfStreamException) { return 0; }
            catch (Exception ex) { Console.Error.WriteLine(ex.Message); return 1; }
        }

        void Send(Kind kind, ulong id, byte[] data = null)
        {
            Frame.Write(output, kind, id, data);
        }

        bool Handle(Frame f)
        {
            using (var r = new BinaryReader(new MemoryStream(f.Data, false)))
            {
                switch (f.Kind)
                {
                    case Kind.ConfigureAcceleration:
                        // Windows manages its own engine. AccelerationReady is optional.
                        break;
                    case Kind.PrepareSession:
                        engine = WindowsRecognition.Create();
                        Send(Kind.SessionReady, f.Id, new byte[] { (byte)(engine == null ? 0 : 1) });
                        break;
                    case Kind.ReleaseSession:
                        engine = null;
                        Send(Kind.SessionReleased, f.Id);
                        break;
                    case Kind.AttachBuffer:
                        Attach(r, f.Id);
                        break;
                    case Kind.DetachBuffer:
                        if (map == null || f.Id != generation) throw new InvalidDataException("Stale mapping.");
                        map.Dispose(); map = null;
                        Send(Kind.BufferDetached, f.Id);
                        break;
                    case Kind.Submit:
                        Submit(f, r);
                        break;
                    case Kind.DiscardImage:
                        if (staged != null && staged.Token == f.Id) staged = null;
                        break;
                    case Kind.Cancel:
                        lock (gate) { if (current != null && active == f.Id) current.Cancel(); }
                        break;
                    case Kind.Recognize:
                    case Kind.GroupParagraphs:
                        Start(f);
                        break;
                    case Kind.Shutdown:
                        Drain();
                        Send(Kind.ShutdownAck, 0);
                        return false;
                    default:
                        throw new InvalidDataException("Unexpected OCR operation.");
                }
            }
            return true;
        }

        void Attach(BinaryReader reader, ulong id)
        {
            string path = Frame.ReadText(reader);
            long bytes = checked((long)reader.ReadUInt64());
            if (map != null || bytes < Image.Header + 4 || bytes > Image.Header + Image.MaxPixels * 4)
                throw new InvalidDataException("Invalid image mapping.");
            using (var stream = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete))
            {
                if (stream.Length != bytes) throw new InvalidDataException("Incorrect mapping size.");
                map = MemoryMappedFile.CreateFromFile(stream, null, 0, MemoryMappedFileAccess.Read,
                    HandleInheritability.None, true);
            }
            capacity = bytes; generation = id; lastSequence = 0;
            Send(Kind.BufferAttached, id);
        }

        void Submit(Frame frame, BinaryReader r)
        {
            ulong id = r.ReadUInt64();
            int width = checked((int)r.ReadUInt32()), height = checked((int)r.ReadUInt32());
            uint stride = r.ReadUInt32();
            ulong sequence = r.ReadUInt64();
            if (map == null || id != generation || sequence <= lastSequence || staged != null ||
                width <= 0 || height <= 0 || (long)width * height > Image.MaxPixels || stride != width * 4)
                throw new InvalidDataException("Invalid image submission.");
            int length = width * height * 4;
            if ((long)length + Image.Header > capacity) throw new InvalidDataException("Truncated image slot.");
            byte[] slot = new byte[Image.Header + length];
            using (var view = map.CreateViewAccessor(0, slot.Length, MemoryMappedFileAccess.Read))
                if (view.ReadArray(0, slot, 0, slot.Length) != slot.Length) throw new EndOfStreamException();
            if (BitConverter.ToUInt64(slot, 0) != sequence || BitConverter.ToUInt32(slot, 8) != 1 ||
                BitConverter.ToInt32(slot, 12) != width || BitConverter.ToInt32(slot, 16) != height ||
                BitConverter.ToUInt32(slot, 20) != stride || BitConverter.ToInt32(slot, 24) != length ||
                BitConverter.ToUInt32(slot, 28) != 0x544f4c53)
                throw new InvalidDataException("Image slot metadata mismatch.");
            staged = new Image { Width = width, Height = height, Slot = slot, Token = frame.Id, Submission = frame.Data };
            lastSequence = sequence;
            Send(Kind.ImageConsumed, frame.Id, Frame.Pack(w => { w.Write(id); w.Write(sequence); }));
        }

        void Start(Frame frame)
        {
            Image image = staged;
            if (image == null || image.Token != frame.Id) throw new InvalidDataException("No matching staged image.");
            staged = null;
            lock (gate)
            {
                if (current != null) throw new InvalidDataException("Concurrent inference.");
                active = frame.Id;
                var job = current = new CancellationTokenSource();
                var session = engine;
                work = Task.Run(async () =>
                {
                    byte[] result;
                    bool group = frame.Kind == Kind.GroupParagraphs;
                    try
                    {
                        result = group ? Paragraphs.Group(image, frame.Data, job.Token)
                                       : await WindowsRecognition.Run(session, image, job.Token).ConfigureAwait(false);
                    }
                    catch (Exception ex)
                    {
                        result = Frame.Pack(w => { w.Write((byte)0); Frame.Text(w, ex.Message); });
                    }
                    lock (gate)
                    {
                        if (job.IsCancellationRequested)
                            result = Frame.Pack(w => { w.Write((byte)2); Frame.Text(w, "Cancelled"); });
                        current = null;
                        job.Dispose();
                        Send(group ? Kind.ParagraphsComplete : Kind.Complete, frame.Id, result);
                    }
                });
            }
        }

        void Drain()
        {
            lock (gate) { if (current != null) current.Cancel(); }
            work.GetAwaiter().GetResult();
        }

        public void Dispose()
        {
            Drain();
            if (map != null) map.Dispose();
            output.Dispose();
        }
    }
}
