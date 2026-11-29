"""Keep ESPHome's IPv4-only captive DNS receiver on an IPv4 socket."""

from importlib.resources import files

import esphome.config_validation as cv
from esphome.components import esp32, web_server_base
from esphome.core import CORE, EsphomeError
from esphome.helpers import write_file_if_changed

DEPENDENCIES = ["esp32", "captive_portal"]
CONFIG_SCHEMA = cv.Schema({})


async def to_code(config):
    # Remove this workaround once upstream supports dual-stack DNS peers.
    # recvfrom() uses sockaddr_in, too small for IPv4-mapped IPv6 addresses.
    source = files(web_server_base).joinpath("dns_server_esp32_idf.cpp").read_text()
    replacements = (
        (
            "socket::socket_ip_loop_monitored(SOCK_DGRAM, IPPROTO_UDP)",
            "socket::socket_loop_monitored(AF_INET, SOCK_DGRAM, IPPROTO_UDP)",
        ),
        (
            """struct sockaddr_storage server_addr = {};
  socklen_t addr_len = socket::set_sockaddr_any((struct sockaddr *) &server_addr, sizeof(server_addr), DNS_PORT);""",
            """struct sockaddr_in server_addr = {};
  server_addr.sin_family = AF_INET;
  server_addr.sin_port = htons(DNS_PORT);
  server_addr.sin_addr.s_addr = INADDR_ANY;
  socklen_t addr_len = sizeof(server_addr);""",
        ),
    )
    if "struct sockaddr_in client_addr;" not in source or any(
        source.count(old) != 1 for old, _ in replacements
    ):
        raise EsphomeError("ESPHome captive DNS changed. Review or remove portal_dns_ipv4.")
    for old, new in replacements:
        source = source.replace(old, new)

    # Compile a private copy outside the src glob. Keep the upstream header and
    # all DNS parsing, loop registration and teardown in sync with ESPHome.
    write_file_if_changed(CORE.relative_build_path("portal_dns_ipv4.cpp"), source)
    esp32.add_src_cmake("""
set(dns_dir "${CMAKE_CURRENT_SOURCE_DIR}/esphome/components/web_server_base")
set(dns_copy "${CMAKE_CURRENT_SOURCE_DIR}/../portal_dns_ipv4.cpp")
set_source_files_properties("${dns_dir}/dns_server_esp32_idf.cpp" PROPERTIES HEADER_FILE_ONLY TRUE)
set_source_files_properties("${dns_copy}" PROPERTIES INCLUDE_DIRECTORIES "${dns_dir}")
target_sources(${COMPONENT_LIB} PRIVATE "${dns_copy}")
""")
