# get IDF version for comparison
set(idf_version "${IDF_VERSION_MAJOR}.${IDF_VERSION_MINOR}")

# set conversion sources
set(COMPONENT_SRCDIRS ./conversions)

set(COMPONENT_PRIV_INCLUDEDIRS ./conversions/private_include)

set(COMPONENT_ADD_INCLUDEDIRS ./driver/include
                              ./conversions/include)

set(COMPONENT_REQUIRES esp_driver_gpio esp_driver_ledc esp_driver_i2c esp_driver_spi)

# # set driver sources only for supported platforms
if((IDF_TARGET STREQUAL "esp32s3") OR (IDF_TARGET STREQUAL "esp32s2"))
  list(APPEND COMPONENT_SRCDIRS ./driver
                                ./target)
  if(CONFIG_BF30A2_SUPPORT)
    list(APPEND COMPONENT_SRCDIRS ./sensors/bf30a2)
  endif()

  if(CONFIG_BF3901_SUPPORT)
    list(APPEND COMPONENT_SRCDIRS ./sensors/bf3901)
  endif()

  list(APPEND COMPONENT_PRIV_INCLUDEDIRS ./driver/private_include
                                         ./target/private_include)
  if(CONFIG_BF30A2_SUPPORT)
    list(APPEND COMPONENT_PRIV_INCLUDEDIRS ./sensors/bf30a2/private_include)
  endif()

  if(CONFIG_BF3901_SUPPORT)
    list(APPEND COMPONENT_PRIV_INCLUDEDIRS ./sensors/bf3901/private_include)
  endif()

  set(COMPONENT_PRIV_REQUIRES freertos nvs_flash)

  set(min_version_for_esp_timer "4.2")

  if (idf_version VERSION_GREATER_EQUAL min_version_for_esp_timer)
    list(APPEND COMPONENT_PRIV_REQUIRES esp_timer)
  endif()

else()  # NOT support target
  message(FATAL_ERROR "Current Target not support spi camera.")

endif()

register_component()
