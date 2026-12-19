# Copies SOURCE into the folder DESTINATION if SOURCE exists; run with cmake -P. Unchanged files
# (same timestamp) are skipped.
if(EXISTS "${SOURCE}")
    file(COPY "${SOURCE}" DESTINATION "${DESTINATION}")
endif()
