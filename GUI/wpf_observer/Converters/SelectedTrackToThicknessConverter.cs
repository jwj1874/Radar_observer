using System;
using System.Collections.Generic;
using System.Linq;
using System.Text;
using System.Threading.Tasks;
using System.Globalization;
using System.Windows.Data;
using wpf_observer.Models;

namespace wpf_observer.Converters
{
    public class SelectedTrackToThicknessConverter : IMultiValueConverter
    {
        public object Convert(object[] values, Type targetType, object parameter, CultureInfo culture)
        {
            if (values.Length < 2)
                return 1.5;

            var currentTrack = values[0] as AircraftTrack;
            var selectedTrack = values[1] as AircraftTrack;

            if (currentTrack != null && selectedTrack != null && ReferenceEquals(currentTrack, selectedTrack))
                return 4.0;

            return 1.5;
        }

        public object[] ConvertBack(object value, Type[] targetTypes, object parameter, CultureInfo culture)
        {
            throw new NotImplementedException();
        }
    }
}
