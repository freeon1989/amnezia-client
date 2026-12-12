set(COUNTRY_THEME_DIR "${CMAKE_CURRENT_LIST_DIR}")

function(amnezia_add_country_theme_resources target)
    file(GLOB country_theme_backgrounds CONFIGURE_DEPENDS
        "${COUNTRY_THEME_DIR}/assets/backgrounds/*.jpg")
    file(GLOB country_theme_heroines CONFIGURE_DEPENDS
        "${COUNTRY_THEME_DIR}/assets/heroines/*.png")
    file(GLOB country_theme_flags CONFIGURE_DEPENDS
        "${COUNTRY_THEME_DIR}/assets/flags/*.png")

    qt_add_resources(${target} country_theme_backgrounds
        PREFIX "/country_theme"
        BASE "${COUNTRY_THEME_DIR}/assets"
        BIG_RESOURCES
        FILES ${country_theme_backgrounds}
    )
    qt_add_resources(${target} country_theme_heroines
        PREFIX "/country_theme"
        BASE "${COUNTRY_THEME_DIR}/assets"
        BIG_RESOURCES
        FILES ${country_theme_heroines}
    )
    qt_add_resources(${target} country_theme_flags
        PREFIX "/country_theme"
        BASE "${COUNTRY_THEME_DIR}/assets"
        BIG_RESOURCES
        FILES ${country_theme_flags}
    )
endfunction()
