# KyNangSo board sources; tests are built separately.
set(KYNANGSO_BOARD_SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/features/sepay/credit_voice.cc"
    "${CMAKE_CURRENT_LIST_DIR}/features/face/face_theme.cc"
    "${CMAKE_CURRENT_LIST_DIR}/features/face/face_theme_service.cc"
    "${CMAKE_CURRENT_LIST_DIR}/features/firmware/robot_ota.cc"
    "${CMAKE_CURRENT_LIST_DIR}/features/bluetooth/bluetooth_service.cc"
    "${CMAKE_CURRENT_LIST_DIR}/features/quick_learning/quick_learning_session.cc"
    "${CMAKE_CURRENT_LIST_DIR}/kynangso_robot.cc"
    "${CMAKE_CURRENT_LIST_DIR}/core/robot_controller.cc"
    "${CMAKE_CURRENT_LIST_DIR}/core/robot_script.cc"
    "${CMAKE_CURRENT_LIST_DIR}/core/robot_settings.cc"
    "${CMAKE_CURRENT_LIST_DIR}/display/oled/oled_display_controller.cc"
    "${CMAKE_CURRENT_LIST_DIR}/display/oled/robot_oled_font_10.c"
    "${CMAKE_CURRENT_LIST_DIR}/display/oled/secondary_display.cc"
    "${CMAKE_CURRENT_LIST_DIR}/display/tft/kynangso_robot_display.cc"
    "${CMAKE_CURRENT_LIST_DIR}/display/tft/robot_eyes.cc"
    "${CMAKE_CURRENT_LIST_DIR}/display/tft/robot_info_shuttle_view.cc"
    "${CMAKE_CURRENT_LIST_DIR}/display/tft/robot_lunar_calendar_view.cc"
    "${CMAKE_CURRENT_LIST_DIR}/display/tft/robot_cultural_reading_view.cc"
    "${CMAKE_CURRENT_LIST_DIR}/display/tft/robot_lottery_draw_view.cc"
    "${CMAKE_CURRENT_LIST_DIR}/display/tft/robot_market_bulletin_view.cc"
    "${CMAKE_CURRENT_LIST_DIR}/display/tft/robot_name_wheel_view.cc"
    "${CMAKE_CURRENT_LIST_DIR}/display/tft/robot_random_list_view.cc"
    "${CMAKE_CURRENT_LIST_DIR}/display/tft/robot_story_view.cc"
    "${CMAKE_CURRENT_LIST_DIR}/display/tft/robot_info_font.c"
    "${CMAKE_CURRENT_LIST_DIR}/display/tft/robot_info_bold_20.c"
    "${CMAKE_CURRENT_LIST_DIR}/display/tft/robot_info_bold_36.c"
    "${CMAKE_CURRENT_LIST_DIR}/display/tft/robot_info_bold_48.c"
    "${CMAKE_CURRENT_LIST_DIR}/display/tft/robot_screen_layout.cc"
    "${CMAKE_CURRENT_LIST_DIR}/display/tft/robot_spectrum.cc"
    "${CMAKE_CURRENT_LIST_DIR}/display/tft/robot_time_font.c"
    "${CMAKE_CURRENT_LIST_DIR}/display/tft/robot_time_view.cc"
    "${CMAKE_CURRENT_LIST_DIR}/features/live_tv/robot_live_tv.cc"
    "${CMAKE_CURRENT_LIST_DIR}/features/live_tv/robot_tv_controller.cc"
    "${CMAKE_CURRENT_LIST_DIR}/features/traffic_camera/robot_traffic_camera.cc"
    "${CMAKE_CURRENT_LIST_DIR}/features/media/robot_music_session.cc"
    "${CMAKE_CURRENT_LIST_DIR}/features/motion/robot_drive.cc"
    "${CMAKE_CURRENT_LIST_DIR}/features/lighting/robot_edison.cc"
    "${CMAKE_CURRENT_LIST_DIR}/features/payment/robot_qr_code.cc"
    "${CMAKE_CURRENT_LIST_DIR}/features/storage/sd_storage.cc"
    "${CMAKE_CURRENT_LIST_DIR}/features/time/robot_time_service.cc"
    "${CMAKE_CURRENT_LIST_DIR}/features/wait_screen/wait_screen_pack.cc"
    "${CMAKE_CURRENT_LIST_DIR}/features/time/vietnamese_lunar_calendar.cc"
    "${CMAKE_CURRENT_LIST_DIR}/integration/robot_bridge_provisioning.cc"
    "${CMAKE_CURRENT_LIST_DIR}/integration/robot_mcp_tools.cc"
    "${CMAKE_CURRENT_LIST_DIR}/integration/web_chat_bridge.cc"
    "${CMAKE_CURRENT_LIST_DIR}/web/server/sd_web_server.cc"
    "${CMAKE_CURRENT_LIST_DIR}/web/server/tv_web_server.cc"
    "${CMAKE_CURRENT_LIST_DIR}/web/server/web_server.cc"
)
if(CONFIG_KYNANGSO_ROBOT_VL53L0X_SUPPORT)
    list(APPEND KYNANGSO_BOARD_SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/features/sensors/vl53l0x_safety.cc"
    )
endif()
if(NOT CMAKE_BUILD_EARLY_EXPANSION)
    set(pack_web "${CMAKE_CURRENT_LIST_DIR}/scripts/pack_web.py")
    set(web_header "${CMAKE_CURRENT_BINARY_DIR}/kynangso_web_gzip.h")
    file(GLOB_RECURSE web_inputs CONFIGURE_DEPENDS
         "${CMAKE_CURRENT_LIST_DIR}/web/ui/*.h" "${CMAKE_CURRENT_LIST_DIR}/web/ui/*.js")
    add_custom_command(OUTPUT "${web_header}"
        COMMAND "${PYTHON}" "${pack_web}" "${CMAKE_CXX_COMPILER}" "${web_header}"
        DEPENDS "${pack_web}" ${web_inputs}
        VERBATIM)
    add_custom_target(kynangso_web_assets DEPENDS "${web_header}")
endif()
list(APPEND BOARD_SOURCES ${KYNANGSO_BOARD_SOURCES})
list(APPEND INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}")
