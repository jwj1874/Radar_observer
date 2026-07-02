namespace wpf_observer.Services
{
    public static class DwellChannelMapper
    {
        private static readonly (double PhiDeg, int ChannelId)[] ChannelPhiMap =
        {
            (-32.0, 1),
            (-20.5, 2),
            (-10.0, 3),
            (0.0, 4),
            (10.0, 5),
            (20.5, 6),
            (32.0, 7)
        };

        public static int GetChannelId(double phiDeg)
        {
            double minimumDifference = double.MaxValue;
            int selectedChannelId = ChannelPhiMap[0].ChannelId;

            for (int index = 0; index < ChannelPhiMap.Length; index++)
            {
                double difference = System.Math.Abs(phiDeg - ChannelPhiMap[index].PhiDeg);
                if (difference >= minimumDifference)
                    continue;

                minimumDifference = difference;
                selectedChannelId = ChannelPhiMap[index].ChannelId;
            }

            return selectedChannelId;
        }

        public static int ChannelCount => ChannelPhiMap.Length;
    }
}
