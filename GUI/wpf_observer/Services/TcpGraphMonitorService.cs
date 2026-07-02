using System;
using System.Diagnostics;
using System.IO;
using System.Net;
using System.Net.Sockets;
using System.Threading;
using System.Threading.Tasks;

namespace wpf_observer.Services
{
    public class TcpGraphMonitorService : IDisposable
    {
        private const uint Magic = 0xDEADBEEF;
        private const int HeaderSize = 16;

        private readonly string _bindIpAddress;
        private readonly int _port;
        private readonly DwellGraphFileStoreService _graphFileStoreService;

        private TcpListener _listener;
        private CancellationTokenSource _cancellationTokenSource;

        public event EventHandler<uint> GraphsSaved;

        public TcpGraphMonitorService(DwellGraphFileStoreService graphFileStoreService, string bindIpAddress = null, int port = 9999)
        {
            _graphFileStoreService = graphFileStoreService ?? throw new ArgumentNullException(nameof(graphFileStoreService));
            _bindIpAddress = bindIpAddress;
            _port = port;
        }

        public void Start()
        {
            if (_listener != null)
                return;

            _cancellationTokenSource = new CancellationTokenSource();
            IPAddress bindAddress = ResolveBindAddress(_bindIpAddress);
            _listener = new TcpListener(bindAddress, _port);
            _listener.Start();
            Debug.WriteLine($"[TcpGraphMonitorService] Listening on {bindAddress}:{_port}...");
            Task.Run(() => AcceptLoopAsync(_cancellationTokenSource.Token));
        }

        public void Stop()
        {
            _cancellationTokenSource?.Cancel();
            _listener?.Stop();
            _listener = null;
            _cancellationTokenSource = null;
        }

        private async Task AcceptLoopAsync(CancellationToken cancellationToken)
        {
            try
            {
                while (!cancellationToken.IsCancellationRequested && _listener != null)
                {
                    TcpClient client = await _listener.AcceptTcpClientAsync().ConfigureAwait(false);
                    _ = Task.Run(() => HandleClientAsync(client, cancellationToken), cancellationToken);
                }
            }
            catch (ObjectDisposedException)
            {
            }
            catch (SocketException)
            {
            }
        }

        private async Task HandleClientAsync(TcpClient client, CancellationToken cancellationToken)
        {
            using (client)
            using (NetworkStream stream = client.GetStream())
            {
                try
                {
                    while (!cancellationToken.IsCancellationRequested)
                    {
                        byte[] headerBuffer;

                        try
                        {
                            headerBuffer = await ReadExactAsync(stream, HeaderSize, cancellationToken).ConfigureAwait(false);
                        }
                        catch (EndOfStreamException)
                        {
                            break;
                        }

                        uint magic = ReadUInt32BigEndian(headerBuffer, 0);
                        uint dwellId = ReadUInt32BigEndian(headerBuffer, 4);
                        int fastTimeCount = checked((int)ReadUInt32BigEndian(headerBuffer, 8));
                        int pulseCount = checked((int)ReadUInt32BigEndian(headerBuffer, 12));

                        if (magic == 0 && dwellId == 0 && fastTimeCount == 0 && pulseCount == 0)
                        {
                            break;
                        }

                        if (magic != Magic)
                        {
                            break;
                        }

                        int sampleCount = checked(fastTimeCount * pulseCount);
                        float[,] rawSignalMap = await ReadFloatMatrixAsync(stream, fastTimeCount, pulseCount, sampleCount, cancellationToken).ConfigureAwait(false);

                        float[,] pulseCompressionMap = await ReadFloatMatrixAsync(stream, fastTimeCount, pulseCount, sampleCount, cancellationToken).ConfigureAwait(false);

                        float[,] dopplerPowerMap = await ReadFloatMatrixAsync(stream, fastTimeCount, pulseCount, sampleCount, cancellationToken).ConfigureAwait(false);

                        float[,] thresholdMap = await ReadFloatMatrixAsync(stream, fastTimeCount, pulseCount, sampleCount, cancellationToken).ConfigureAwait(false);

                        bool[,] detectionMask = await ReadBoolMaskAsync(stream, fastTimeCount, pulseCount, sampleCount, cancellationToken).ConfigureAwait(false);



                        _graphFileStoreService.SaveGraphDimensions(dwellId, fastTimeCount, pulseCount);
                        _graphFileStoreService.SaveFloatMatrix(dwellId, DwellGraphKind.RawSignalPower, rawSignalMap);
                        _graphFileStoreService.SaveFloatMatrix(dwellId, DwellGraphKind.PulseCompression, pulseCompressionMap);
                        _graphFileStoreService.SaveFloatMatrix(dwellId, DwellGraphKind.DopplerPowerMap, dopplerPowerMap);
                        _graphFileStoreService.SaveFloatMatrix(dwellId, DwellGraphKind.CfarThresholdMap, thresholdMap);
                        _graphFileStoreService.SaveBoolMask(dwellId, detectionMask);

                        GraphsSaved?.Invoke(this, dwellId);
                    }
                }
                catch (OperationCanceledException)
                {
                }
                catch (Exception)
                {
                }
            }
        }

        private static async Task<byte[]> ReadExactAsync(Stream stream, int byteCount, CancellationToken cancellationToken)
        {
            byte[] buffer = new byte[byteCount];
            int totalRead = 0;

            while (totalRead < byteCount)
            {
                int read = await stream.ReadAsync(buffer, totalRead, byteCount - totalRead, cancellationToken).ConfigureAwait(false);
                if (read <= 0)
                    throw new EndOfStreamException();

                totalRead += read;
            }

            return buffer;
        }

        private static async Task<float[,]> ReadFloatMatrixAsync(
            Stream stream,
            int rows,
            int cols,
            int sampleCount,
            CancellationToken cancellationToken)
        {
            byte[] raw = await ReadExactAsync(stream, checked(sampleCount * sizeof(float)), cancellationToken).ConfigureAwait(false);
            var data = new float[rows, cols];

            int offset = 0;
            for (int r = 0; r < rows; r++)
            {
                for (int c = 0; c < cols; c++)
                {
                    data[r, c] = ReadSingleBigEndian(raw, offset);
                    offset += sizeof(float);
                }
            }

            return data;
        }

        private static async Task<bool[,]> ReadBoolMaskAsync(
            Stream stream,
            int rows,
            int cols,
            int sampleCount,
            CancellationToken cancellationToken)
        {
            byte[] raw = await ReadExactAsync(stream, checked(sampleCount * sizeof(int)), cancellationToken).ConfigureAwait(false);
            var data = new bool[rows, cols];

            int offset = 0;
            for (int r = 0; r < rows; r++)
            {
                for (int c = 0; c < cols; c++)
                {
                    data[r, c] = ReadInt32BigEndian(raw, offset) != 0;
                    offset += sizeof(int);
                }
            }

            return data;
        }

        private static uint ReadUInt32BigEndian(byte[] buffer, int offset)
        {
            return ((uint)buffer[offset] << 24)
                | ((uint)buffer[offset + 1] << 16)
                | ((uint)buffer[offset + 2] << 8)
                | buffer[offset + 3];
        }

        private static int ReadInt32BigEndian(byte[] buffer, int offset)
        {
            return ((int)buffer[offset] << 24)
                | (buffer[offset + 1] << 16)
                | (buffer[offset + 2] << 8)
                | buffer[offset + 3];
        }

        private static float ReadSingleBigEndian(byte[] buffer, int offset)
        {
            byte[] bytes = new byte[4];
            bytes[0] = buffer[offset + 3];
            bytes[1] = buffer[offset + 2];
            bytes[2] = buffer[offset + 1];
            bytes[3] = buffer[offset];
            return BitConverter.ToSingle(bytes, 0);
        }

        private static IPAddress ResolveBindAddress(string bindIpAddress)
        {
            if (string.IsNullOrWhiteSpace(bindIpAddress))
                return IPAddress.Any;

            if (IPAddress.TryParse(bindIpAddress, out IPAddress address))
                return address;

            return IPAddress.Any;
        }

        public void Dispose()
        {
            Stop();
        }
    }
}
