#include "AlcGainController.hpp"

#include <algorithm>
#include <cmath>
#include <QList>

namespace
{
  int constexpr reduction_step_tenths_db {10};
  int constexpr samples_before_reduction {2};
}

AlcGainController::Decision AlcGainController::observe (
    int alc_percent, bool transmitting, int threshold_percent,
    int attenuation_tenths_db, int maximum_attenuation_tenths_db)
{
  Decision result;
  result.attenuation_tenths_db = attenuation_tenths_db;

  if (!transmitting || alc_percent < 0)
    {
      reset ();
      return result;
    }

  if (alc_percent <= threshold_percent)
    {
      consecutive_high_samples_ = 0;
      limit_reported_ = false;
      return result;
    }

  ++consecutive_high_samples_;
  if (consecutive_high_samples_ < samples_before_reduction)
    {
      return result;
    }

  if (attenuation_tenths_db >= maximum_attenuation_tenths_db)
    {
      if (!limit_reported_)
        {
          result.action = Action::AtLimit;
          limit_reported_ = true;
        }
      return result;
    }

  result.action = Action::Reduce;
  result.attenuation_tenths_db = std::min (
      maximum_attenuation_tenths_db,
      attenuation_tenths_db + reduction_step_tenths_db);
  limit_reported_ = false;
  return result;
}

void AlcGainController::reset ()
{
  consecutive_high_samples_ = 0;
  limit_reported_ = false;
}

int parseFlrigYaesuAlcPercent (QByteArray const& response)
{
  auto decoded = response.trimmed ();
  if (!decoded.contains ("RM4"))
    {
      decoded.clear ();
      auto const fields = response.simplified ().split (' ');
      for (auto const& field : fields)
        {
          bool ok {false};
          auto const value = field.toInt (&ok, 16);
          if (!ok || value < 0 || value > 255)
            {
              return -1;
            }
          decoded.append (static_cast<char> (value));
        }
    }

  auto const marker = decoded.lastIndexOf ("RM4");
  if (marker < 0 || marker + 7 > decoded.size ()
      || decoded.at (marker + 6) != ';')
    {
      return -1;
    }

  auto const raw_field = decoded.mid (marker + 3, 3);
  for (auto const character : raw_field)
    {
      if (character < '0' || character > '9') return -1;
    }

  bool ok {false};
  auto const raw_value = raw_field.toInt (&ok);
  if (!ok || raw_value < 0 || raw_value > 255) return -1;
  return std::min (100, static_cast<int> (std::ceil (raw_value / 2.56)));
}
