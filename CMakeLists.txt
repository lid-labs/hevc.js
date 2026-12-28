cmake_minimum_required(VERSION 3.16)
project(hevc-decode VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Options
option(BUILD_TESTS "Build unit tests" ON)
option(BUILD_WASM "Build WebAssembly target" OFF)
option(HEVC_DEBUG "Enable debug logging" OFF)

# Warnings
add_compile_options(-Wall -Wextra -Wpedantic -Werror)

# Debug : AddressSanitizer
if(CMAKE_BUILD_TYPE STREQUAL "Debug" AND NOT BUILD_WASM)
    add_compile_options(-fsanitize=address -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address)
endif()

# Debug logging
if(HEVC_DEBUG OR CMAKE_BUILD_TYPE STREQUAL "Debug")
    add_compile_definitions(HEVC_DEBUG=1)
endif()

# Library
add_library(hevc-decode-lib
    src/bitstream/bitstream_reader.cpp
    src/bitstream/nal_parser.cpp
    src/common/picture.cpp
    src/common/thread_pool.cpp
    src/syntax/profile_tier_level.cpp
    src/syntax/vps.cpp
    src/syntax/sps.cpp
    src/syntax/pps.cpp
    src/syntax/slice_header.cpp
    src/syntax/parameter_sets.cpp
    src/decoding/cabac.cpp
    src/decoding/syntax_elements.cpp
    src/decoding/coding_tree.cpp
    src/decoding/residual_coding.cpp
    src/decoding/transform.cpp
    src/decoding/intra_prediction.cpp
    src/decoding/inter_prediction.cpp
    src/decoding/interpolation.cpp
    src/decoding/dpb.cpp
    src/decoding/decoder.cpp
    src/filters/deblocking.cpp
    src/filters/sao.cpp
    src/wasm/hevc_api.cpp
)

target_include_directories(hevc-decode-lib PUBLIC
    ${CMAKE_SOURCE_DIR}/src
)

# CLI executable
add_executable(hevc-decode
    src/main.cpp
)

target_link_libraries(hevc-decode PRIVATE hevc-decode-lib)

# Decode-only benchmark (tools/hevc_bench.cpp), native only
if(NOT BUILD_WASM)
    add_executable(hevc-bench tools/hevc_bench.cpp)
    target_link_libraries(hevc-bench PRIVATE hevc-decode-lib)
endif()

# WASM-specific settings
if(BUILD_WASM)
    # WASM target: build the C API as a JS+WASM module (not the CLI)
    add_executable(hevc-wasm src/wasm/hevc_api.cpp)
    target_link_libraries(hevc-wasm PRIVATE hevc-decode-lib)
    set_target_properties(hevc-wasm PROPERTIES
        OUTPUT_NAME "hevc-decode"
        SUFFIX ".js"
    )
    # Enable exceptions + SIMD 128-bit for the whole project in WASM mode
    target_compile_options(hevc-decode-lib PRIVATE -fexceptions -msimd128)
    if(CMAKE_BUILD_TYPE STREQUAL "Debug")
        target_compile_options(hevc-wasm PRIVATE -O0 -g -fexceptions -msimd128)
    else()
        target_compile_options(hevc-wasm PRIVATE -O3 -fexceptions -msimd128)
    endif()
    target_link_options(hevc-wasm PRIVATE
        "SHELL:-s WASM=1"
        "SHELL:-s ALLOW_MEMORY_GROWTH=1"
        "SHELL:-s MODULARIZE=1"
        "SHELL:-s EXPORT_NAME=HEVCDecoderModule"
        "SHELL:-s STACK_SIZE=4194304"
        "SHELL:-s ASSERTIONS=1"
        "SHELL:-s NO_DISABLE_EXCEPTION_CATCHING=1"
        "SHELL:-s EXPORTED_FUNCTIONS=[_hevc_decoder_create,_hevc_decoder_destroy,_hevc_decoder_decode,_hevc_decoder_get_frame_count,_hevc_decoder_get_frame,_hevc_decoder_get_info,_hevc_decoder_feed,_hevc_decoder_drain,_hevc_decoder_get_drained_frame,_hevc_decoder_flush,_hevc_decoder_get_suppressed_picture_count,_hevc_decoder_take_suppressed_pictures,_hevc_decoder_get_dropped_picture_count,_hevc_frame_layout,_malloc,_free]"
        "SHELL:-s EXPORTED_RUNTIME_METHODS=[ccall,cwrap,getValue,HEAPU8,HEAPU16]"
    )
    # Don't build the native CLI in WASM mode
    set_target_properties(hevc-decode PROPERTIES EXCLUDE_FROM_ALL TRUE)
endif()

# Tests
if(BUILD_TESTS AND NOT BUILD_WASM)
    include(FetchContent)
    FetchContent_Declare(
        googletest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG v1.14.0
    )
    FetchContent_MakeAvailable(googletest)

    enable_testing()

    add_executable(hevc_tests
        tests/unit/test_bitstream_reader.cpp
        tests/unit/test_nal_parser.cpp
        tests/unit/test_picture.cpp
        tests/unit/test_parameter_sets.cpp
        tests/unit/test_cabac.cpp
        tests/unit/test_incremental.cpp
        tests/unit/test_ref_pic_lists.cpp
        tests/unit/test_pic_output_flag.cpp
        tests/unit/test_rasl_output.cpp
        tests/unit/test_end_of_sequence.cpp
        tests/unit/test_error_containment.cpp
        tests/unit/test_thread_pool.cpp
    )

    target_link_libraries(hevc_tests PRIVATE
        hevc-decode-lib
        GTest::gtest_main
    )

    target_compile_definitions(hevc_tests PRIVATE
        FIXTURES_DIR="${CMAKE_SOURCE_DIR}/tests/conformance/fixtures"
    )

    include(GoogleTest)
    # A non-terminating decode loop must fail the suite, not stall it.
    gtest_discover_tests(hevc_tests PROPERTIES TIMEOUT 120)

    # Oracle tests — compare decoded YUV MD5 against reference
    # These tests require the decoder to produce YUV output (-o flag)
    # They are labeled "oracle" so they can be run separately: ctest -L oracle
    set(FIXTURES_DIR "${CMAKE_SOURCE_DIR}/tests/conformance/fixtures")
    set(ORACLE_SCRIPT "${CMAKE_SOURCE_DIR}/tools/oracle_test.sh")

    # All oracle tests skip gracefully when decoder can't produce output yet
    # Exit code 2 = SKIP (decoder not implemented for this feature)

    # Toy bitstreams — ultra-simple for step-by-step debugging (64x64, 1 CTU)
    add_test(NAME oracle_toy_qp30
        COMMAND ${ORACLE_SCRIPT} ${FIXTURES_DIR}/toy_qp30.265 64 64
            9f59878470d904dc2e162d3d191611af $<TARGET_FILE:hevc-decode>)
    set_tests_properties(oracle_toy_qp30 PROPERTIES LABELS "oracle;phase4;toy"
        SKIP_RETURN_CODE 2)

    add_test(NAME oracle_toy_qp45
        COMMAND ${ORACLE_SCRIPT} ${FIXTURES_DIR}/toy_qp45.265 64 64
            52ca5108bd4354383a9d29d96cf64b47 $<TARGET_FILE:hevc-decode>)
    set_tests_properties(oracle_toy_qp45 PROPERTIES LABELS "oracle;phase4;toy"
        SKIP_RETURN_CODE 2)

    add_test(NAME oracle_toy_qp10
        COMMAND ${ORACLE_SCRIPT} ${FIXTURES_DIR}/toy_qp10.265 64 64
            ff469ce7e872152490b9b39b0d05dd7b $<TARGET_FILE:hevc-decode>)
    set_tests_properties(oracle_toy_qp10 PROPERTIES LABELS "oracle;phase4;toy"
        SKIP_RETURN_CODE 2)

    # Phase 4 — I-only, no filters
    add_test(NAME oracle_i_64x64_qp22
        COMMAND ${ORACLE_SCRIPT} ${FIXTURES_DIR}/i_64x64_qp22.265 64 64
            48c64cd2de381113913149e92065d66c $<TARGET_FILE:hevc-decode>)
    set_tests_properties(oracle_i_64x64_qp22 PROPERTIES LABELS "oracle;phase4"
        SKIP_RETURN_CODE 2)

    # Phase 5 — P-frames, no filters
    add_test(NAME oracle_p_qcif_10f
        COMMAND ${ORACLE_SCRIPT} ${FIXTURES_DIR}/p_qcif_10f.265 176 144
            921650ab84b8e366a1aa4e16f2527e46 $<TARGET_FILE:hevc-decode>)
    set_tests_properties(oracle_p_qcif_10f PROPERTIES LABELS "oracle;phase5"
        SKIP_RETURN_CODE 2)

    # Phase 5 — B-frames, no filters
    add_test(NAME oracle_b_qcif_10f
        COMMAND ${ORACLE_SCRIPT} ${FIXTURES_DIR}/b_qcif_10f.265 176 144
            dffe2712c0561c75ee40256d59299826 $<TARGET_FILE:hevc-decode>)
    set_tests_properties(oracle_b_qcif_10f PROPERTIES LABELS "oracle;phase5"
        SKIP_RETURN_CODE 2)

    # Phase 6 — I-frame with deblocking only
    add_test(NAME oracle_i_64x64_deblock
        COMMAND ${ORACLE_SCRIPT} ${FIXTURES_DIR}/i_64x64_deblock.265 64 64
            576ef497ceedffa01709ddfaa13c76c3 $<TARGET_FILE:hevc-decode>)
    set_tests_properties(oracle_i_64x64_deblock PROPERTIES LABELS "oracle;phase6"
        SKIP_RETURN_CODE 2)

    # Phase 6 — I-frame with SAO only
    add_test(NAME oracle_i_64x64_sao
        COMMAND ${ORACLE_SCRIPT} ${FIXTURES_DIR}/i_64x64_sao.265 64 64
            eacb4952591daa891e8dc5344c6c34ee $<TARGET_FILE:hevc-decode>)
    set_tests_properties(oracle_i_64x64_sao PROPERTIES LABELS "oracle;phase6"
        SKIP_RETURN_CODE 2)

    # Phase 6 — I-frame with deblocking + SAO
    add_test(NAME oracle_i_64x64_full
        COMMAND ${ORACLE_SCRIPT} ${FIXTURES_DIR}/i_64x64_full.265 64 64
            dcb7ae02b4514b6e7fd801ae691d901a $<TARGET_FILE:hevc-decode>)
    set_tests_properties(oracle_i_64x64_full PROPERTIES LABELS "oracle;phase6"
        SKIP_RETURN_CODE 2)

    # Phase 6 — Full pipeline (B-frames + deblocking + SAO) = Main profile milestone
    add_test(NAME oracle_full_qcif_10f
        COMMAND ${ORACLE_SCRIPT} ${FIXTURES_DIR}/full_qcif_10f.265 176 144
            a4984ee61d18ac9619808c5338132eaa $<TARGET_FILE:hevc-decode>)
    set_tests_properties(oracle_full_qcif_10f PROPERTIES LABELS "oracle;phase6;milestone"
        SKIP_RETURN_CODE 2)

    # Open-GOP streams carrying RASL pictures (§8.1). The MD5 of the cut stream is
    # the whole point: ffmpeg drops the RASL pictures of its opening CRA, so the
    # hash only matches a decoder that applies the PicOutputFlag override. The
    # uncut stream has its CRA mid-stream, where those pictures are decodable and
    # output — it fails if the override reaches too far.
    add_test(NAME oracle_opengop_qcif_12f
        COMMAND ${ORACLE_SCRIPT} ${FIXTURES_DIR}/opengop_qcif_12f.265 176 144
            06e53846ff51cf35cadc97a080147e82 $<TARGET_FILE:hevc-decode>)
    set_tests_properties(oracle_opengop_qcif_12f PROPERTIES LABELS "oracle;phase6"
        SKIP_RETURN_CODE 2)

    add_test(NAME oracle_opengop_qcif_cra_first
        COMMAND ${ORACLE_SCRIPT} ${FIXTURES_DIR}/opengop_qcif_cra_first.265 176 144
            9c249fb00174f2f6e6fbb3457c10679b $<TARGET_FILE:hevc-decode>)
    set_tests_properties(oracle_opengop_qcif_cra_first PROPERTIES LABELS "oracle;phase6"
        SKIP_RETURN_CODE 2)

    # The uncut stream with an end-of-sequence NAL before its second CRA: 12 coded,
    # 7 out. ffmpeg drops that CRA's RASL set and the two pictures of the first
    # sequence still pending output (§C.5.2.2), so the hash needs both rules.
    add_test(NAME oracle_opengop_qcif_eos
        COMMAND ${ORACLE_SCRIPT} ${FIXTURES_DIR}/opengop_qcif_eos.265 176 144
            47416569a3f352b681855d50a3895490 $<TARGET_FILE:hevc-decode>)
    set_tests_properties(oracle_opengop_qcif_eos PROPERTIES LABELS "oracle;phase6"
        SKIP_RETURN_CODE 2)

    # Coding tools no other fixture uses (#300), from tools/gen_coding_tool_fixtures.sh:
    # transform skip, and scaling lists sent in the SPS — asymmetric, so the hash only
    # matches a decoder that places the coefficients through the diagonal scan.
    add_test(NAME oracle_tskip_qcif_6f
        COMMAND ${ORACLE_SCRIPT} ${FIXTURES_DIR}/tskip_qcif_6f.265 176 144
            5ad310626adaab5f06237b5b2a0d5834 $<TARGET_FILE:hevc-decode>)
    set_tests_properties(oracle_tskip_qcif_6f PROPERTIES LABELS "oracle;phase6"
        SKIP_RETURN_CODE 2)

    add_test(NAME oracle_scaling_list_qcif_6f
        COMMAND ${ORACLE_SCRIPT} ${FIXTURES_DIR}/scaling_list_qcif_6f.265 176 144
            96cd30a17f4dab096e324d3cfd93f5c7 $<TARGET_FILE:hevc-decode>)
    set_tests_properties(oracle_scaling_list_qcif_6f PROPERTIES LABELS "oracle;phase6"
        SKIP_RETURN_CODE 2)

    add_test(NAME oracle_merge_8x4_480p_16f
        COMMAND ${ORACLE_SCRIPT} ${FIXTURES_DIR}/merge_8x4_480p_16f.265 832 480
            6485fca72247e3bb0c2e2fca487e9690 $<TARGET_FILE:hevc-decode>)
    set_tests_properties(oracle_merge_8x4_480p_16f PROPERTIES LABELS "oracle;phase5"
        SKIP_RETURN_CODE 2)

    # JCT-VC conformance bitstreams, with the MD5 shipped alongside each (HM output).
    # RPLM_B has several slices per picture with differing reference picture lists:
    # it fails on a decoder that builds the lists once per picture (#299).
    add_test(NAME oracle_rplm_a_qualcomm_4
        COMMAND ${ORACLE_SCRIPT} ${FIXTURES_DIR}/RPLM_A_qualcomm_4.265 416 240
            011794872709c341880ee42ade036ed3 $<TARGET_FILE:hevc-decode>)
    set_tests_properties(oracle_rplm_a_qualcomm_4 PROPERTIES LABELS "oracle;phase5;conformance"
        SKIP_RETURN_CODE 2)

    add_test(NAME oracle_rplm_b_qualcomm_4
        COMMAND ${ORACLE_SCRIPT} ${FIXTURES_DIR}/RPLM_B_qualcomm_4.265 416 240
            653ac7c46fa7b9d7d966e3db317eb938 $<TARGET_FILE:hevc-decode>)
    set_tests_properties(oracle_rplm_b_qualcomm_4 PROPERTIES LABELS "oracle;phase5;conformance"
        SKIP_RETURN_CODE 2)

    # SLIST: scaling lists sent in the SPS and the PPS, switched between pictures,
    # with transform skip on. None matched before #301; all four do with #301 and #306.
    add_test(NAME oracle_slist_a_sony_5
        COMMAND ${ORACLE_SCRIPT} ${FIXTURES_DIR}/SLIST_A_Sony_5.265 832 480
            b00bc5362e6fad1a0e704aad8e69b863 $<TARGET_FILE:hevc-decode>)
    set_tests_properties(oracle_slist_a_sony_5 PROPERTIES LABELS "oracle;phase6;conformance"
        SKIP_RETURN_CODE 2)
    add_test(NAME oracle_slist_b_sony_9
        COMMAND ${ORACLE_SCRIPT} ${FIXTURES_DIR}/SLIST_B_Sony_9.265 832 480
            312b4ebb3e885587d5e12b78aa95977a $<TARGET_FILE:hevc-decode>)
    set_tests_properties(oracle_slist_b_sony_9 PROPERTIES LABELS "oracle;phase6;conformance"
        SKIP_RETURN_CODE 2)
    add_test(NAME oracle_slist_c_sony_4
        COMMAND ${ORACLE_SCRIPT} ${FIXTURES_DIR}/SLIST_C_Sony_4.265 832 480
            61024c25cbd60e9bf86dbe3bc5b9b48b $<TARGET_FILE:hevc-decode>)
    set_tests_properties(oracle_slist_c_sony_4 PROPERTIES LABELS "oracle;phase6;conformance"
        SKIP_RETURN_CODE 2)
    add_test(NAME oracle_slist_d_sony_9
        COMMAND ${ORACLE_SCRIPT} ${FIXTURES_DIR}/SLIST_D_Sony_9.265 832 480
            8d38ce43b17627ff1f86e526bfb7ffc4 $<TARGET_FILE:hevc-decode>)
    set_tests_properties(oracle_slist_d_sony_9 PROPERTIES LABELS "oracle;phase6;conformance"
        SKIP_RETURN_CODE 2)

    # TILES: 5x5 tiles with spacing and loop_filter_across_tiles_enabled_flag drawn
    # per picture, one slice (A) or several (B) per picture (#233).
    add_test(NAME oracle_tiles_a_cisco_2
        COMMAND ${ORACLE_SCRIPT} ${FIXTURES_DIR}/TILES_A_Cisco_2.265 1920 1080
            946f0771fa87d49f684f96871c9c3c88 $<TARGET_FILE:hevc-decode>)
    set_tests_properties(oracle_tiles_a_cisco_2 PROPERTIES LABELS "oracle;phase10;conformance"
        SKIP_RETURN_CODE 2)
    add_test(NAME oracle_tiles_b_cisco_1
        COMMAND ${ORACLE_SCRIPT} ${FIXTURES_DIR}/TILES_B_Cisco_1.265 1920 1080
            3382291f2b19ee2d760647d4cc756e95 $<TARGET_FILE:hevc-decode>)
    set_tests_properties(oracle_tiles_b_cisco_1 PROPERTIES LABELS "oracle;phase10;conformance"
        SKIP_RETURN_CODE 2)

    # WPP with independent and dependent slice segments (WPP_A), one CTB wide
    # (WPP_D), and dependent segments over tiles (DBLK_D) (#312, #314, #319).
    add_test(NAME oracle_wpp_a_ericsson_main_2
        COMMAND ${ORACLE_SCRIPT} ${FIXTURES_DIR}/WPP_A_ericsson_MAIN_2.265 416 240
            cd7e815eb47e8138fec2185d4de84304 $<TARGET_FILE:hevc-decode>)
    set_tests_properties(oracle_wpp_a_ericsson_main_2 PROPERTIES LABELS "oracle;phase10;conformance"
        SKIP_RETURN_CODE 2)
    add_test(NAME oracle_wpp_d_ericsson_main_2
        COMMAND ${ORACLE_SCRIPT} ${FIXTURES_DIR}/WPP_D_ericsson_MAIN_2.265 64 240
            f710612103f386c415be3e6300693451 $<TARGET_FILE:hevc-decode>)
    set_tests_properties(oracle_wpp_d_ericsson_main_2 PROPERTIES LABELS "oracle;phase10;conformance"
        SKIP_RETURN_CODE 2)
    add_test(NAME oracle_dblk_d_vixs_2
        COMMAND ${ORACLE_SCRIPT} ${FIXTURES_DIR}/DBLK_D_VIXS_2.265 1280 720
            f6f3075edca573f5dfe4e352d26170f1 $<TARGET_FILE:hevc-decode>)
    set_tests_properties(oracle_dblk_d_vixs_2 PROPERTIES LABELS "oracle;phase10;conformance"
        SKIP_RETURN_CODE 2)

    # 3x3 tiles with loop_filter_across_tiles_enabled_flag = 0 and SAO on: the
    # only combination in the v1 suite that reaches SAO's tile boundary tests (#233).
    add_test(NAME oracle_dblk_e_vixs_2
        COMMAND ${ORACLE_SCRIPT} ${FIXTURES_DIR}/DBLK_E_VIXS_2.265 1280 720
            1f94d56d9e462967cad73284ed0f43f9 $<TARGET_FILE:hevc-decode>)
    set_tests_properties(oracle_dblk_e_vixs_2 PROPERTIES LABELS "oracle;phase10;conformance"
        SKIP_RETURN_CODE 2)

    # PCM coding units: sample bit depths, alignment, contexts, loop filtering (#315).
    add_test(NAME oracle_ipcm_b_nec_3
        COMMAND ${ORACLE_SCRIPT} ${FIXTURES_DIR}/ipcm_B_NEC_3.265 416 240
            23a3b7024fd9bc64b946b9961ab0f51e $<TARGET_FILE:hevc-decode>)
    set_tests_properties(oracle_ipcm_b_nec_3 PROPERTIES LABELS "oracle;phase6;conformance"
        SKIP_RETURN_CODE 2)
    add_test(NAME oracle_ipcm_c_nec_3
        COMMAND ${ORACLE_SCRIPT} ${FIXTURES_DIR}/ipcm_C_NEC_3.265 416 240
            c3e74c399b73a5ab2dbd20523f583464 $<TARGET_FILE:hevc-decode>)
    set_tests_properties(oracle_ipcm_c_nec_3 PROPERTIES LABELS "oracle;phase6;conformance"
        SKIP_RETURN_CODE 2)
    add_test(NAME oracle_ipcm_d_nec_3
        COMMAND ${ORACLE_SCRIPT} ${FIXTURES_DIR}/ipcm_D_NEC_3.265 416 240
            aa64a16240064bc2a90fadf979a62a7b $<TARGET_FILE:hevc-decode>)
    set_tests_properties(oracle_ipcm_d_nec_3 PROPERTIES LABELS "oracle;phase6;conformance"
        SKIP_RETURN_CODE 2)
    add_test(NAME oracle_ipcm_e_nec_2
        COMMAND ${ORACLE_SCRIPT} ${FIXTURES_DIR}/ipcm_E_NEC_2.265 416 240
            e1cd7a16d3f6a342855044ccba3e41f5 $<TARGET_FILE:hevc-decode>)
    set_tests_properties(oracle_ipcm_e_nec_2 PROPERTIES LABELS "oracle;phase6;conformance"
        SKIP_RETURN_CODE 2)

    # constrained_intra_pred_flag: intra prediction ignores samples of inter CUs (#317).
    add_test(NAME oracle_cip_a_panasonic_3
        COMMAND ${ORACLE_SCRIPT} ${FIXTURES_DIR}/CIP_A_Panasonic_3.265 416 240
            4cbf601ba98d63f642defab5eaa12c8d $<TARGET_FILE:hevc-decode>)
    set_tests_properties(oracle_cip_a_panasonic_3 PROPERTIES LABELS "oracle;phase5;conformance"
        SKIP_RETURN_CODE 2)
    add_test(NAME oracle_cip_b_nec_3
        COMMAND ${ORACLE_SCRIPT} ${FIXTURES_DIR}/cip_B_NEC_3.265 416 240
            1315714c7b3f3237b469259f66d9b7aa $<TARGET_FILE:hevc-decode>)
    set_tests_properties(oracle_cip_b_nec_3 PROPERTIES LABELS "oracle;phase5;conformance"
        SKIP_RETURN_CODE 2)
    add_test(NAME oracle_cip_c_panasonic_2
        COMMAND ${ORACLE_SCRIPT} ${FIXTURES_DIR}/CIP_C_Panasonic_2.265 416 240
            ed985932fef2aa8a74ded970070bdab2 $<TARGET_FILE:hevc-decode>)
    set_tests_properties(oracle_cip_c_panasonic_2 PROPERTIES LABELS "oracle;phase5;conformance"
        SKIP_RETURN_CODE 2)

    # Parallel merge level 3: 8x4/4x8 PUs of an 8x8 CU share one merge list, and
    # the bi-to-uni restriction still reads their own size (#316).
    add_test(NAME oracle_pmerge_b_ti_3
        COMMAND ${ORACLE_SCRIPT} ${FIXTURES_DIR}/PMERGE_B_TI_3.265 416 240
            7d0e57ebdbbc6633c972083a17d97550 $<TARGET_FILE:hevc-decode>)
    set_tests_properties(oracle_pmerge_b_ti_3 PROPERTIES LABELS "oracle;phase5;conformance"
        SKIP_RETURN_CODE 2)

    # POC derivation, the output process and a 16x16 minimum transform size (#320).
    add_test(NAME oracle_poc_a_bossen_3
        COMMAND ${ORACLE_SCRIPT} ${FIXTURES_DIR}/POC_A_Bossen_3.265 416 240
            faf33bec64d3e58c426ed2772903a0bf $<TARGET_FILE:hevc-decode>)
    set_tests_properties(oracle_poc_a_bossen_3 PROPERTIES LABELS "oracle;phase6;conformance"
        SKIP_RETURN_CODE 2)
    add_test(NAME oracle_nut_a_ericsson_5
        COMMAND ${ORACLE_SCRIPT} ${FIXTURES_DIR}/NUT_A_ericsson_5.265 416 240
            9dbe33badd0cc6dfcd1b53e546968fbd $<TARGET_FILE:hevc-decode>)
    set_tests_properties(oracle_nut_a_ericsson_5 PROPERTIES LABELS "oracle;phase6;conformance"
        SKIP_RETURN_CODE 2)
    add_test(NAME oracle_bumping_a_ericsson_1
        COMMAND ${ORACLE_SCRIPT} ${FIXTURES_DIR}/BUMPING_A_ericsson_1.265 416 240
            64f213eb1cf45614f0eeb50fd1b725bf $<TARGET_FILE:hevc-decode>)
    set_tests_properties(oracle_bumping_a_ericsson_1 PROPERTIES LABELS "oracle;phase6;conformance"
        SKIP_RETURN_CODE 2)
    add_test(NAME oracle_tusize_a_samsung_1
        COMMAND ${ORACLE_SCRIPT} ${FIXTURES_DIR}/TUSIZE_A_Samsung_1.265 2560 1600
            5e6c198c852e92cdcca0e137fc2610c4 $<TARGET_FILE:hevc-decode>)
    set_tests_properties(oracle_tusize_a_samsung_1 PROPERTIES LABELS "oracle;phase6;conformance"
        SKIP_RETURN_CODE 2)

    # Long-term references in TMVP, and PPSs that arrive before their SPS (#321).
    # VPSSPSPPS_A changes resolution every picture; the size only labels a failure.
    add_test(NAME oracle_rps_e_qualcomm_5
        COMMAND ${ORACLE_SCRIPT} ${FIXTURES_DIR}/RPS_E_qualcomm_5.265 416 240
            c30d38bbd7ea483dc7ffe81325118e16 $<TARGET_FILE:hevc-decode>)
    set_tests_properties(oracle_rps_e_qualcomm_5 PROPERTIES LABELS "oracle;phase6;conformance"
        SKIP_RETURN_CODE 2)
    add_test(NAME oracle_vpsspspps_a_mainconcept_1
        COMMAND ${ORACLE_SCRIPT} ${FIXTURES_DIR}/VPSSPSPPS_A_MainConcept_1.265 176 144
            1ddf74263cb4953cfdfcf99c563d88ea $<TARGET_FILE:hevc-decode>)
    set_tests_properties(oracle_vpsspspps_a_mainconcept_1 PROPERTIES LABELS "oracle;phase6;conformance"
        SKIP_RETURN_CODE 2)

    # Real-world bitstreams — Big Buck Bunny (Main profile, full pipeline)
    add_test(NAME oracle_bbb1080_50f
        COMMAND ${ORACLE_SCRIPT} ${FIXTURES_DIR}/bbb1080_50f.265 1920 1080
            a7c12e24701e3636ce58246033bff6ed $<TARGET_FILE:hevc-decode>)
    set_tests_properties(oracle_bbb1080_50f PROPERTIES LABELS "oracle;phase6;realworld"
        SKIP_RETURN_CODE 2)

    add_test(NAME oracle_bbb4k_25f
        COMMAND ${ORACLE_SCRIPT} ${FIXTURES_DIR}/bbb4k_25f.265 3840 2160
            69f2ba71153ec5f3c1573fed17631ed4 $<TARGET_FILE:hevc-decode>)
    set_tests_properties(oracle_bbb4k_25f PROPERTIES LABELS "oracle;phase6;realworld"
        SKIP_RETURN_CODE 2)

    # Phase 7 — 10-bit (Main 10 profile)
    add_test(NAME oracle_i_64x64_10bit
        COMMAND ${ORACLE_SCRIPT} ${FIXTURES_DIR}/i_64x64_10bit.265 64 64
            230cf887beecf0dc1722a823f998de47 $<TARGET_FILE:hevc-decode> yuv420p10le)
    set_tests_properties(oracle_i_64x64_10bit PROPERTIES LABELS "oracle;phase7;main10"
        SKIP_RETURN_CODE 2)

    add_test(NAME oracle_full_qcif_10f_10bit
        COMMAND ${ORACLE_SCRIPT} ${FIXTURES_DIR}/full_qcif_10f_10bit.265 176 144
            19efbf36509c6ecb86e42a7f709998b5 $<TARGET_FILE:hevc-decode> yuv420p10le)
    set_tests_properties(oracle_full_qcif_10f_10bit PROPERTIES LABELS "oracle;phase7;main10;milestone"
        SKIP_RETURN_CODE 2)

    # Edge-case conformance tests (generated by tools/fetch_conformance.sh)
    if(EXISTS "${CMAKE_SOURCE_DIR}/tests/conformance/edge-cases/manifest.cmake")
        include("${CMAKE_SOURCE_DIR}/tests/conformance/edge-cases/manifest.cmake")
    endif()
endif()
