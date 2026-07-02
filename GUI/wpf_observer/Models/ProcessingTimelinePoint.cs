using System.ComponentModel;
using System.Runtime.CompilerServices;

namespace wpf_observer.Models
{
    public class ProcessingTimelinePoint : INotifyPropertyChanged
    {
        private bool _isLatest;

        public uint DwellId { get; set; }

        public double TotalMilliseconds { get; set; }

        public string DisplayText { get; set; }

        public double X { get; set; }

        public double Y { get; set; }

        public bool IsLatest
        {
            get => _isLatest;
            set
            {
                if (_isLatest == value)
                    return;

                _isLatest = value;
                OnPropertyChanged();
            }
        }

        public event PropertyChangedEventHandler PropertyChanged;

        protected void OnPropertyChanged([CallerMemberName] string propertyName = null)
        {
            PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(propertyName));
        }
    }
}
