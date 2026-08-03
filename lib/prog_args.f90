MODULE prog_args
  CHARACTER(len=80) :: shm_key
  CHARACTER(len=500) :: exe_dir = '.', data_dir = '.', temp_dir = '.'
  LOGICAL :: jt65_evidence_output = .FALSE.
END MODULE prog_args
