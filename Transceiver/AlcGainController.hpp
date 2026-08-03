#ifndef ALC_GAIN_CONTROLLER_HPP_
#define ALC_GAIN_CONTROLLER_HPP_

#include <QByteArray>

class AlcGainController
{
public:
  enum class Action
  {
    None,
    Reduce,
    AtLimit
  };

  struct Decision
  {
    Action action {Action::None};
    int attenuation_tenths_db {0};
  };

  Decision observe (int alc_percent, bool transmitting, int threshold_percent,
                    int attenuation_tenths_db, int maximum_attenuation_tenths_db);
  void reset ();

private:
  int consecutive_high_samples_ {0};
  bool limit_reported_ {false};
};

// FLrig's raw CAT endpoint transports bytes as space-separated hexadecimal.
// Returns -1 when the response is not a valid Yaesu RM4 meter reply.
int parseFlrigYaesuAlcPercent (QByteArray const& response);

#endif
