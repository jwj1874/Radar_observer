using System;
using System.Windows;
using wpf_observer.Models;

namespace wpf_observer.ViewModels
{
    public partial class MainDashboardViewModel
    {
        private void MarkDataReceived()
        {
            _lastDataReceivedUtc = DateTime.UtcNow;
            IsCommunicationOnline = true;
        }

        private void CommunicationStatusTimer_Tick(object sender, EventArgs e)
        {
            IsCommunicationOnline = DateTime.UtcNow - _lastDataReceivedUtc <= TimeSpan.FromSeconds(1);
            OnPropertyChanged(nameof(CurrentTimeText));
            OnPropertyChanged(nameof(CurrentDateText));
        }

        private void TcpGraphMonitorService_GraphsSaved(object sender, uint dwellId)
        {
            if (Application.Current?.Dispatcher == null || Application.Current.Dispatcher.CheckAccess())
            {
                MarkDataReceived();
                return;
            }

            Application.Current.Dispatcher.BeginInvoke(new Action(MarkDataReceived));
        }

        private void SignalService_FrameGenerated(object sender, RadarSignalFrame frame)
        {
            _signalFrameStoreService.SaveFrame(frame);

            if (Application.Current?.Dispatcher == null || Application.Current.Dispatcher.CheckAccess())
            {
                MarkDataReceived();
                ApplySignalFrame(frame);
                return;
            }

            Application.Current.Dispatcher.BeginInvoke(new Action(() =>
            {
                MarkDataReceived();
                ApplySignalFrame(frame);
            }));
        }
    }
}
