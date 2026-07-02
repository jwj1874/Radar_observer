using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Net;
using System.Net.Sockets;
using System.Threading;
using System.Threading.Tasks;
using wpf_observer.Models;

namespace wpf_observer.Services
{
    public class UdpSignalMonitorService : IDisposable
    {
        private readonly string _bindIpAddress;
        private readonly int _port;
        private readonly TrackIdentityService _trackIdentityService;
        private UdpClient _udpClient;
        private CancellationTokenSource _cancellationTokenSource;

        public event EventHandler<RadarSignalFrame> FrameReceived;

        public UdpSignalMonitorService(string bindIpAddress = null, int port = 7777)
        {
            _bindIpAddress = bindIpAddress;
            _port = port;
            _trackIdentityService = new TrackIdentityService();
        }

        public void Start()
        {
            if (_udpClient != null)
                return;

            _cancellationTokenSource = new CancellationTokenSource();
            IPAddress bindAddress = ResolveBindAddress(_bindIpAddress);
            _udpClient = new UdpClient(new IPEndPoint(bindAddress, _port));
            WriteLog($"[UdpSignalMonitorService] Listening on {bindAddress}:{_port}...");
            Task.Run(() => ReceiveLoopAsync(_cancellationTokenSource.Token));
        }

        public void Stop()
        {
            _cancellationTokenSource?.Cancel();
            _udpClient?.Close();
            _udpClient = null;
            _cancellationTokenSource = null;
        }

        private async Task ReceiveLoopAsync(CancellationToken cancellationToken)
        {
            try
            {
                while (!cancellationToken.IsCancellationRequested && _udpClient != null)
                {
                    UdpReceiveResult result = await _udpClient.ReceiveAsync();
                    WriteLog($"[UdpSignalMonitorService] Received UDP packet from {result.RemoteEndPoint.Address}:{result.RemoteEndPoint.Port} ({result.Buffer.Length} bytes)");
                    RadarSignalFrame frame = TryParseFrame(result.Buffer);
                    if (frame == null)
                    {
                        WriteLog("[UdpSignalMonitorService] Packet received but frame parsing failed.");
                        continue;
                    }

                    WriteLog($"[UdpSignalMonitorService] Parsed frame: dwellId={frame.DwellId}, targetNum={frame.TargetNum}, theta={frame.ThetaDeg:F1}, phi={frame.PhiDeg:F1}");
                    FrameReceived?.Invoke(this, frame);
                }
            }
            catch (ObjectDisposedException)
            {
            }
            catch (SocketException)
            {
            }
            catch (Exception)
            {
            }
        }

        private RadarSignalFrame TryParseFrame(byte[] buffer)
        {
            const int headerSize = 56;
            const int targetSize = 8;

            if (buffer == null || buffer.Length < headerSize)
                return null;

            uint dwellId = ReadUInt32BigEndian(buffer, 0);
            uint targetNum = ReadUInt32BigEndian(buffer, 4);
            float thetaDeg = ReadSingleBigEndian(buffer, 8);
            float phiDeg = ReadSingleBigEndian(buffer, 12);
            double pcTime = ReadDoubleBigEndian(buffer, 16);
            double mtiTime = ReadDoubleBigEndian(buffer, 24);
            double mtdTime = ReadDoubleBigEndian(buffer, 32);
            double cfarTime = ReadDoubleBigEndian(buffer, 40);
            double clusterTime = ReadDoubleBigEndian(buffer, 48);
            long expectedSize = headerSize + (long)targetNum * targetSize;
            if (expectedSize != buffer.Length)
                return null;

            var frame = new RadarSignalFrame
            {
                DwellId = dwellId,
                TargetNum = targetNum,
                ThetaDeg = thetaDeg,
                PhiDeg = phiDeg,
                PcTime = pcTime,
                MtiTime = mtiTime,
                MtdTime = mtdTime,
                CfarTime = cfarTime,
                ClusterTime = clusterTime
            };

            for (int index = 0; index < targetNum; index++)
            {
                int offset = headerSize + (index * targetSize);
                float distance = ReadSingleBigEndian(buffer, offset);
                float speed = ReadSingleBigEndian(buffer, offset + 4);
                var target = new RadarSignalTarget
                {
                    ChannelId = GetChannelId(phiDeg),
                    ThetaDeg = thetaDeg,
                    PhiDeg = phiDeg,
                    DistanceMeters = distance,
                    RadialSpeedMetersPerSecond = speed
                };

                frame.Targets.Add(target);
            }

            _trackIdentityService.AssignIdentities(frame);
            return frame;
        }

        private static int GetChannelId(double phiDeg) => DwellChannelMapper.GetChannelId(phiDeg);

        private static uint ReadUInt32BigEndian(byte[] buffer, int offset)
        {
            return ((uint)buffer[offset] << 24)
                | ((uint)buffer[offset + 1] << 16)
                | ((uint)buffer[offset + 2] << 8)
                | buffer[offset + 3];
        }

        private static double ReadDoubleBigEndian(byte[] buffer, int offset)
        {
            var bytes = new byte[8];
            bytes[0] = buffer[offset + 7];
            bytes[1] = buffer[offset + 6];
            bytes[2] = buffer[offset + 5];
            bytes[3] = buffer[offset + 4];
            bytes[4] = buffer[offset + 3];
            bytes[5] = buffer[offset + 2];
            bytes[6] = buffer[offset + 1];
            bytes[7] = buffer[offset];
            return BitConverter.ToDouble(bytes, 0);
        }

        private static float ReadSingleBigEndian(byte[] buffer, int offset)
        {
            var bytes = new byte[4];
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

        private static void WriteLog(string message)
        {
            Console.WriteLine(message);
            Debug.WriteLine(message);
        }

        public void Dispose()
        {
            Stop();
        }
    }
}
