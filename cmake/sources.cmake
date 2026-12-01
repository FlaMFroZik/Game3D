# Список исходных файлов и копирование ресурсов рядом с исполняемым файлом.

set(GAME3D_SOURCES
    main.c
    image.c
    image/pixel.c
    map/game_dir.c
    map/gen.c
    map/gen_noise.c
    map/gen_sample.c
    map/list.c
    map/map.c
    map/map_coll.c
    map/map_cube.c
    map/map_opts.c
    map/map_parse.c
    map/map_path.c
    map/map_render.c
    map/map_token.c
    menu/hud.c
    menu/menu_direct.c
    menu/menu_main.c
    menu/menu_map.c
    menu/menu_multi.c
    menu/session_menu.c
    menu/session_play.c
    model/emf.c
    model/emf_header.c
    model/emf_save.c
    model/prefab.c
    model/prefab_load.c
    model/prefab_path.c
    network/browser.c
    network/browser_file.c
    network/mp_model.c
    network/mp_proto.c
    network/mp_sync.c
    network/multiplayer.c
    network/sockg.c
    network/sockg_codec.c
    network/sockg_io.c
    network/sockg_open.c
    physics/coll.c
    physics/move.c
    physics/physics.c
    physics/terrain.c
    render/font.c
    render/font_atlas.c
    render/font_draw.c
    render/font_utf8.c
    render/prim.c
    render/prim_geom.c
    render/render.c
    render/render_remote.c
    render/render_world.c
    render/texpool.c
    render/ui.c
    render/ui_widgets.c
    render/win_keys.c
    render/win_mouse.c
    render/window.c
)

function(game3d_setup_assets TARGET_NAME)
    set(_font_src ${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/DejaVuSans.ttf)
    set(_srv_src  ${CMAKE_CURRENT_SOURCE_DIR}/servers.txt)

    if(NOT EXISTS ${_font_src})
        message(FATAL_ERROR "Interface font not found: ${_font_src}")
    endif()
    if(NOT EXISTS ${_srv_src})
        message(FATAL_ERROR "Server list template not found: ${_srv_src}")
    endif()

    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/assets/models)
        add_custom_command(TARGET ${TARGET_NAME} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_directory
                    "${CMAKE_CURRENT_SOURCE_DIR}/assets/models"
                    "$<TARGET_FILE_DIR:${TARGET_NAME}>/assets/models"
            VERBATIM)
    endif()

    add_custom_command(TARGET ${TARGET_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${TARGET_NAME}>/assets/fonts"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${_font_src}" "$<TARGET_FILE_DIR:${TARGET_NAME}>/assets/fonts/DejaVuSans.ttf"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${_srv_src}" "$<TARGET_FILE_DIR:${TARGET_NAME}>/servers.txt"
        VERBATIM)
endfunction()
