using System;
using System.IO;
using System.Text;

namespace SnowShot.WindowsOcr
{
    internal enum Kind : ushort
    {
        Hello = 1, Ready, Submit, Cancel, Complete, Shutdown, ShutdownAck,
        PrepareSession, SessionReady, ReleaseSession, SessionReleased,
        AttachBuffer, BufferAttached, Recognize, ImageConsumed, DetachBuffer,
        BufferDetached, DiscardImage, ConfigureAcceleration, AccelerationReady,
        GroupParagraphs, ParagraphsComplete
    }

    internal sealed class Frame
    {
        internal const int MaxPayload = 1024 * 1024;
        internal Kind Kind;
        internal ulong Id;
        internal byte[] Data;

        internal static Frame Read(BinaryReader reader)
        {
            if (reader.ReadUInt32() != 0x52434f53 || reader.ReadUInt16() != 8)
                throw new InvalidDataException("Invalid Snow Shot protocol header.");
            var frame = new Frame { Kind = (Kind)reader.ReadUInt16(), Id = reader.ReadUInt64() };
            uint size = reader.ReadUInt32();
            frame.Data = ReadBytes(reader, size);
            return frame;
        }

        internal static byte[] ReadBytes(BinaryReader reader, uint size)
        {
            if (size > MaxPayload) throw new InvalidDataException("Oversize protocol payload.");
            byte[] bytes = reader.ReadBytes((int)size);
            if (bytes.Length != size) throw new EndOfStreamException();
            return bytes;
        }

        internal static void Write(BinaryWriter writer, Kind kind, ulong id, byte[] data = null)
        {
            int count = data == null ? 0 : data.Length;
            if (count > MaxPayload) throw new InvalidDataException("OCR response exceeds protocol limit.");
            lock (writer)
            {
                using (var stream = new MemoryStream(20 + count))
                using (var frame = new BinaryWriter(stream))
                {
                    frame.Write(0x52434f53u);
                    frame.Write((ushort)8);
                    frame.Write((ushort)kind);
                    frame.Write(id);
                    frame.Write((uint)count);
                    if (count != 0) frame.Write(data);
                    writer.Write(stream.GetBuffer(), 0, (int)stream.Length);
                }
                writer.Flush();
            }
        }

        internal static byte[] Pack(Action<BinaryWriter> serialize)
        {
            using (var stream = new MemoryStream())
            using (var writer = new BinaryWriter(stream))
            {
                serialize(writer);
                if (stream.Length > MaxPayload) throw new InvalidDataException("OCR response exceeds protocol limit.");
                return stream.ToArray();
            }
        }

        internal static string ReadText(BinaryReader reader)
        {
            return Encoding.UTF8.GetString(ReadBytes(reader, reader.ReadUInt32()));
        }

        internal static void Text(BinaryWriter writer, string value)
        {
            byte[] bytes = Encoding.UTF8.GetBytes(value);
            writer.Write((uint)bytes.Length);
            writer.Write(bytes);
        }
    }
}
