#ifndef EXTERNAL_DECODE_POLICY_HPP__
#define EXTERNAL_DECODE_POLICY_HPP__

namespace ExternalDecodePolicy
{
  inline bool may_adopt_existing_native_row (
    bool canonical_row_exists, bool has_external_history,
    bool has_live_external_record)
  {
    return canonical_row_exists
      && !has_external_history
      && !has_live_external_record;
  }
}

#endif
