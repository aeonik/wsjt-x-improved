#include "AudioAlertSequence.hpp"

AudioAlertSequence::Alert AudioAlertSequence::take_next (Pending& pending)
{
  while (next_index_ < 12)
    {
      switch (next_index_++)
        {
        case 0:
          if (pending.my_call)
            {
              pending.my_call = false;
              return {"MyCall.wav", 1000};
            }
          break;

        case 1:
          if (pending.dxcc)
            {
              pending.dxcc = false;
              pending.dxcc_on_band = false;
              return {"DXCC.wav", 1200};
            }
          break;

        case 2:
          if (pending.dxcc_on_band)
            {
              pending.dxcc_on_band = false;
              return {"DXCCOnBand.wav", 1800};
            }
          break;

        case 3:
          if (pending.continent)
            {
              pending.continent = false;
              pending.continent_on_band = false;
              pending.grid_on_band = false;
              pending.cq_zone_on_band = false;
              pending.itu_zone_on_band = false;
              return {"Continent.wav", 1000};
            }
          break;

        case 4:
          if (pending.continent_on_band)
            {
              pending.continent_on_band = false;
              pending.grid_on_band = false;
              pending.cq_zone_on_band = false;
              pending.itu_zone_on_band = false;
              return {"ContinentOnBand.wav", 2000};
            }
          break;

        case 5:
          if (pending.cq_zone)
            {
              pending.cq_zone = false;
              pending.cq_zone_on_band = false;
              return {"CQZone.wav", 1500};
            }
          break;

        case 6:
          if (pending.cq_zone_on_band)
            {
              pending.cq_zone_on_band = false;
              return {"CQZoneOnBand.wav", 1800};
            }
          break;

        case 7:
          if (pending.itu_zone)
            {
              pending.itu_zone = false;
              pending.itu_zone_on_band = false;
              pending.grid_on_band = false;
              return {"ITUZone.wav", 1500};
            }
          break;

        case 8:
          if (pending.itu_zone_on_band)
            {
              pending.itu_zone_on_band = false;
              pending.grid_on_band = false;
              return {"ITUZoneOnBand.wav", 1900};
            }
          break;

        case 9:
          if (pending.grid)
            {
              pending.grid = false;
              pending.grid_on_band = false;
              return {"Grid.wav", 1000};
            }
          break;

        case 10:
          if (pending.grid_on_band)
            {
              pending.grid_on_band = false;
              return {"GridOnBand.wav", 1500};
            }
          break;

        case 11:
          if (pending.cq)
            {
              pending.cq = false;
              return {"CQ.wav", 1000};
            }
          break;
        }
    }

  reset ();
  return {};
}
