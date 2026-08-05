#ifndef WATERFALL_UPDATE_POLICY_HPP_
#define WATERFALL_UPDATE_POLICY_HPP_

namespace WaterfallUpdatePolicy
{
  // Only newly received rows may change saved history or FT8 period state.
  constexpr bool isLiveRow (bool scroll, bool replot)
  {
    return scroll && !replot;
  }
}

#endif
