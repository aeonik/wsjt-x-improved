// -*- Mode: C++ -*-
#ifndef AUDIO_ALERT_SEQUENCE_HPP
#define AUDIO_ALERT_SEQUENCE_HPP

class AudioAlertSequence
{
public:
  struct Pending
  {
    bool cq {false};
    bool my_call {false};
    bool dxcc {false};
    bool dxcc_on_band {false};
    bool grid {false};
    bool grid_on_band {false};
    bool continent {false};
    bool continent_on_band {false};
    bool cq_zone {false};
    bool cq_zone_on_band {false};
    bool itu_zone {false};
    bool itu_zone_on_band {false};
  };

  struct Alert
  {
    Alert (char const * name = nullptr, int delay = 0)
      : file_name {name}
      , delay_ms {delay}
    {}

    char const * file_name;
    int delay_ms;

    explicit operator bool () const {return file_name;}
  };

  Alert take_next (Pending&);
  void reset () {next_index_ = 0;}

private:
  int next_index_ {0};
};

#endif // AUDIO_ALERT_SEQUENCE_HPP
