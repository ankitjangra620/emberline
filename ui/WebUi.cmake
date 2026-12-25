# Builds the web UI (this folder) with npm as part of the plugin build,
# so the plugin always embeds an up-to-date page.
#
#   Configure time: if the UI was never built, build it now. The files have to exist before
#                   pamplejuce_add_assets() runs, because that is when assets/ is searched.
#   Build time:     rebuild whenever a UI source file changed, and run npm install again
#                   only when package.json changed. The Assets target waits for this.
#
# Needs Node and npm. If npm is missing, the plugin still builds, and its editor shows a
# "UI not built" message. Turn the automatic build off with -DPLUGIN_BUILD_WEB_UI=OFF
# (then run `npm run build` in this folder yourself).

option(PLUGIN_BUILD_WEB_UI "Build the web UI (ui/) with npm as part of the build" ON)

set(WEB_UI_DIR "${CMAKE_CURRENT_LIST_DIR}")
get_filename_component(WEB_UI_OUTPUT_DIR "${CMAKE_CURRENT_LIST_DIR}/../assets/ui" ABSOLUTE)

function(pamplejuce_add_web_ui)
    if (NOT PLUGIN_BUILD_WEB_UI)
        message(STATUS "Web UI: not built by CMake (PLUGIN_BUILD_WEB_UI is OFF)")
        return()
    endif ()

    find_program(NPM_EXECUTABLE npm)

    if (NOT NPM_EXECUTABLE)
        message(WARNING "Web UI: npm was not found, so the UI is not built. The editor will show 'UI not built' "
                        "until you run `npm install` and `npm run build` in ui/ and rebuild the plugin.")
        return()
    endif ()

    set(install_stamp "${CMAKE_BINARY_DIR}/web-ui-install.stamp")

    # The files that `npm run build` writes (vite.config.ts gives them fixed names).
    # They are declared as the outputs of the build command, so that the build system knows the
    # embedded assets must be regenerated after the UI is rebuilt.
    set(ui_outputs
        "${WEB_UI_OUTPUT_DIR}/index.html"
        "${WEB_UI_OUTPUT_DIR}/index.js"
        "${WEB_UI_OUTPUT_DIR}/index.css")

    # Everything that goes into the UI build. A change to any of these triggers a rebuild.
    file(GLOB_RECURSE ui_sources CONFIGURE_DEPENDS
        "${WEB_UI_DIR}/src/*"
        "${WEB_UI_DIR}/index.html"
        "${WEB_UI_DIR}/vite.config.ts"
        "${WEB_UI_DIR}/tsconfig.json")

    # First build: do it now, so the files exist when pamplejuce_add_assets() looks for them.
    if (NOT EXISTS "${WEB_UI_OUTPUT_DIR}/index.html")
        message(STATUS "Web UI: building for the first time (npm install, then npm run build)")

        set(install_result 1)
        set(build_result 1)

        execute_process(COMMAND "${NPM_EXECUTABLE}" install
            WORKING_DIRECTORY "${WEB_UI_DIR}"
            RESULT_VARIABLE install_result)

        if (install_result EQUAL 0)
            execute_process(COMMAND "${NPM_EXECUTABLE}" run build
                WORKING_DIRECTORY "${WEB_UI_DIR}"
                RESULT_VARIABLE build_result)
        endif ()

        if (install_result EQUAL 0 AND build_result EQUAL 0)
            # Tell the build that npm install is already done.
            file(TOUCH "${install_stamp}")
        else ()
            message(WARNING "Web UI: the first build failed (see the output above). The editor will show "
                            "'UI not built' until `npm run build` works in ui/ and the plugin is rebuilt.")
        endif ()
    endif ()

    add_custom_command(
        OUTPUT "${install_stamp}"
        COMMAND "${NPM_EXECUTABLE}" install
        COMMAND "${CMAKE_COMMAND}" -E touch "${install_stamp}"
        DEPENDS "${WEB_UI_DIR}/package.json"
        WORKING_DIRECTORY "${WEB_UI_DIR}"
        COMMENT "Web UI: npm install"
        USES_TERMINAL
        VERBATIM)

    # npm run build also checks the TypeScript, so a type error stops the whole build here.
    add_custom_command(
        OUTPUT ${ui_outputs}
        COMMAND "${NPM_EXECUTABLE}" run build
        DEPENDS "${install_stamp}" ${ui_sources}
        WORKING_DIRECTORY "${WEB_UI_DIR}"
        COMMENT "Web UI: npm run build"
        USES_TERMINAL
        VERBATIM)

    add_custom_target(WebUi DEPENDS ${ui_outputs})
endfunction()
