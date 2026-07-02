using System;
using System.Diagnostics;
using System.Net.Sockets;
using System.Text;
using System.Threading.Tasks;

namespace wpf_observer.Services
{
    public class ControlCommandService
    {
        private readonly string _host;
        private readonly int _port;

        public ControlCommandService(string host = "192.168.1.162", int port = 4444)
        {
            _host = host;
            _port = port;
        }

        public async Task SendTestStartButtonAsync()
        {
            const string commandText = "START";
            using (var client = new UdpClient())
            {
                byte[] payload = Encoding.UTF8.GetBytes(commandText);
                await client.SendAsync(payload, payload.Length, _host, _port).ConfigureAwait(false);
            }

            Debug.WriteLine($"[ControlCommandService] Sent UDP text '{commandText}' to {_host}:{_port}");
        }
    }
}
