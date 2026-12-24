# The watch's sample texts, which a board's image must not hold (tools/list_sample_texts.py): the
# arguments of that tool, the same for the desk's test and for a board's build. The sample code of
# the watch is the files named sample_* and what stands between `// sample: begin` and `// sample: end`.
# What only the desk builds is left out; a port's program says which texts the board says anyway.

set(watch_port ${CMAKE_CURRENT_LIST_DIR}/../../ports/esp32s3_amoled_175)
set(watch_sample_text_arguments
    --samples ${CMAKE_CURRENT_LIST_DIR}
    --product ${watch_port}/watch/main ${watch_port}/board
    --skip main.cpp scenarios tests platform
    --product-skip tests)
