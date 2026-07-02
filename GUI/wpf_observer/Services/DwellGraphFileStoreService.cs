using System;
using System.IO;

namespace wpf_observer.Services
{
    public enum DwellGraphKind
    {
        RawSignalPower,
        PulseCompression,
        DopplerPowerMap,
        CfarThresholdMap,
        DetectionMask
    }

    public class DwellGraphFileStoreService
    {
        private readonly string _baseDirectory;

        public DwellGraphFileStoreService(string baseDirectory = null)
        {
            _baseDirectory = string.IsNullOrWhiteSpace(baseDirectory)
                ? Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "Resources", "data")
                : baseDirectory;

            Directory.CreateDirectory(_baseDirectory);
        }

        public string GetGraphFilePath(uint dwellId, DwellGraphKind kind)
        {
            string fileName = $"dwell_{dwellId}_{GetGraphFileSuffix(kind)}.bin";
            return Path.Combine(_baseDirectory, fileName);
        }

        public string GetGraphMetadataPath(uint dwellId)
        {
            return Path.Combine(_baseDirectory, $"dwell_{dwellId}_meta.bin");
        }

        public void SaveFloatMatrix(uint dwellId, DwellGraphKind kind, float[,] data)
        {
            if (data == null)
                throw new ArgumentNullException(nameof(data));

            string path = GetGraphFilePath(dwellId, kind);

            using (var stream = new FileStream(path, FileMode.Create, FileAccess.Write, FileShare.Read))
            using (var writer = new BinaryWriter(stream))
            {
                int rows = data.GetLength(0);
                int cols = data.GetLength(1);

                for (int r = 0; r < rows; r++)
                {
                    for (int c = 0; c < cols; c++)
                    {
                        writer.Write(data[r, c]);
                    }
                }
            }
        }

        public void SaveBoolMask(uint dwellId, bool[,] data)
        {
            if (data == null)
                throw new ArgumentNullException(nameof(data));

            string path = GetGraphFilePath(dwellId, DwellGraphKind.DetectionMask);

            using (var stream = new FileStream(path, FileMode.Create, FileAccess.Write, FileShare.Read))
            using (var writer = new BinaryWriter(stream))
            {
                int rows = data.GetLength(0);
                int cols = data.GetLength(1);

                for (int r = 0; r < rows; r++)
                {
                    for (int c = 0; c < cols; c++)
                    {
                        writer.Write(data[r, c] ? 1 : 0);
                    }
                }
            }
        }

        public bool GraphFileExists(uint dwellId, DwellGraphKind kind)
        {
            return File.Exists(GetGraphFilePath(dwellId, kind));
        }

        public void SaveGraphDimensions(uint dwellId, int rows, int cols)
        {
            string path = GetGraphMetadataPath(dwellId);

            using (var stream = new FileStream(path, FileMode.Create, FileAccess.Write, FileShare.Read))
            using (var writer = new BinaryWriter(stream))
            {
                writer.Write(rows);
                writer.Write(cols);
            }
        }

        public bool TryGetGraphDimensions(uint dwellId, out int rows, out int cols)
        {
            string path = GetGraphMetadataPath(dwellId);
            if (!File.Exists(path))
            {
                rows = 0;
                cols = 0;
                return false;
            }

            using (var stream = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite))
            using (var reader = new BinaryReader(stream))
            {
                rows = reader.ReadInt32();
                cols = reader.ReadInt32();
                return rows > 0 && cols > 0;
            }
        }

        private static string GetGraphFileSuffix(DwellGraphKind kind)
        {
            switch (kind)
            {
                case DwellGraphKind.RawSignalPower:
                    return "rxsig_power_map";
                case DwellGraphKind.PulseCompression:
                    return "pc_map";
                case DwellGraphKind.DopplerPowerMap:
                    return "power_map";
                case DwellGraphKind.CfarThresholdMap:
                    return "threshold_map";
                case DwellGraphKind.DetectionMask:
                    return "det_mask";
                default:
                    throw new ArgumentOutOfRangeException(nameof(kind), kind, "Unsupported dwell graph kind.");
            }
        }
    }
}
