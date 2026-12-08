#include "analysis/analyzer.h"
#include "analysis/ruleset_io.h"
#include "analysis/standard_profiles.h"
#include "analysis/yosys_backend.h"
#include "cli/command_line.h"
#include "report/report_writer.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {

int gFailures = 0;

void check(bool condition, const std::string& label) {
    if (!condition) {
        std::cerr << "FAIL: " << label << "\n";
        ++gFailures;
    }
}

void writeFile(const std::filesystem::path& path, const std::string& content) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream ofs(path, std::ios::binary | std::ios::trunc);
    ofs << content;
}

void testYosysRtlilNetlistEnhancement() {
    // Representative Yosys RTLIL JSON exercising:
    // 1) blackbox module skipped, 2) $dlatch -> GJB10157.7.1.3,
    // 3) $eq width mismatch -> GJB10157.8.1, 4) $add truncation -> GJB10157.9.1.2,
    // 5) $adff + $sdff mixed reset -> GJB10157.6.2.1 & polarity conflict -> GJB10157.6.2.2,
    // 6) $memrd over-wide address -> GJB10157.9.4.8,
    // 7) combinational loop -> GJB10157.7.2.2, 8) multi-driver net -> GJB10157.9.1.1.
    const std::string rtlilJson = R"JSON({
      "modules": {
        "VENDOR_PLL_BB": {
          "attributes": { "blackbox": "00000000000000000000000000000001" },
          "ports": {},
          "cells": {}
        },
        "netlist_dut": {
          "attributes": { "src": "rtl/netlist_dut.v:1.1-80.10" },
          "netnames": {
            "latch_q": { "bits": [10] },
            "loop_a":  { "bits": [20] },
            "loop_b":  { "bits": [21] },
            "multi_y": { "bits": [30] }
          },
          "cells": {
            "$latch_0": {
              "type": "$dlatch",
              "attributes": { "src": "rtl/netlist_dut.v:15.5-17.8" },
              "connections": { "EN": [2], "D": [3], "Q": [10] }
            },
            "$eq_0": {
              "type": "$eq",
              "attributes": { "src": "rtl/netlist_dut.v:22.10-22.25" },
              "connections": { "A": [4,5,6,7,8,9,11,12], "B": [13,14,15,16], "Y": [17] }
            },
            "$add_0": {
              "type": "$add",
              "attributes": { "src": "rtl/netlist_dut.v:28.10-28.25" },
              "connections": { "A": [4,5,6,7,8,9,11,12], "B": [4,5,6,7,8,9,11,12], "Y": [13,14,15,16] }
            },
            "$adff_hi": {
              "type": "$adff",
              "attributes": { "src": "rtl/netlist_dut.v:35.5-37.8" },
              "parameters": { "ARST_POLARITY": "1" },
              "connections": { "CLK": [1], "ARST": [2], "D": [3], "Q": [40] }
            },
            "$adff_lo": {
              "type": "$adff",
              "attributes": { "src": "rtl/netlist_dut.v:40.5-42.8" },
              "parameters": { "ARST_POLARITY": "0" },
              "connections": { "CLK": [1], "ARST": [2], "D": [3], "Q": [41] }
            },
            "$sdff_0": {
              "type": "$sdff",
              "attributes": { "src": "rtl/netlist_dut.v:46.5-48.8" },
              "parameters": { "SRST_POLARITY": "1" },
              "connections": { "CLK": [1], "SRST": [2], "D": [3], "Q": [42] }
            },
            "$memrd_0": {
              "type": "$memrd",
              "attributes": { "src": "rtl/netlist_dut.v:55.5-55.30" },
              "parameters": { "SIZE": 16 },
              "connections": { "ADDR": [50,51,52,53,54,55,56,57], "DATA": [60,61,62,63] }
            },
            "$and_loop1": {
              "type": "$and",
              "attributes": { "src": "rtl/netlist_dut.v:62.5-62.20" },
              "connections": { "A": [21], "B": [2], "Y": [20] }
            },
            "$or_loop2": {
              "type": "$or",
              "attributes": { "src": "rtl/netlist_dut.v:63.5-63.20" },
              "connections": { "A": [20], "B": [3], "Y": [21] }
            },
            "$drv1": {
              "type": "$not",
              "attributes": { "src": "rtl/netlist_dut.v:70.5-70.18" },
              "connections": { "A": [2], "Y": [30] }
            },
            "$drv2": {
              "type": "$not",
              "attributes": { "src": "rtl/netlist_dut.v:71.5-71.18" },
              "connections": { "A": [3], "Y": [30] }
            }
          }
        }
      }
    })JSON";

    fpga::analysis::AnalysisOptions opts;
    opts.standardId = "GJB10157-2021";
    fpga::analysis::AnalysisResult result;
    const auto rep = fpga::analysis::analyzeRtlilJson(rtlilJson, opts, result);

    check(rep.executed, "analyzeRtlilJson executes cleanly");
    check(rep.modulesElaborated == 1, "elaborated 1 whitebox module");
    check(rep.blackboxModules == 1, "identified 1 blackbox module");

    auto hasRule = [&](std::string_view rid) {
        return std::ranges::any_of(result.violations, [&](const auto& v) { return v.ruleId == rid; });
    };
    check(hasRule("GJB10157.7.2.1"), "netlist $dlatch maps to GJB10157.7.2.1");
    check(hasRule("GJB10157.8.1"), "netlist $eq width mismatch maps to GJB10157.8.1");
    check(hasRule("GJB10157.9.1.2"), "netlist $add truncation maps to GJB10157.9.1.2");
    check(hasRule("GJB10157.6.2.1"), "netlist mixed $adff/$sdff maps to GJB10157.6.2.1");
    check(hasRule("GJB10157.6.2.2"), "netlist ARST_POLARITY conflict maps to GJB10157.6.2.2");
    check(hasRule("GJB10157.9.4.8"), "netlist over-wide $memrd maps to GJB10157.9.4.8");
    check(hasRule("GJB10157.7.2.2"), "netlist combinational cycle maps to GJB10157.7.2.2");
    check(hasRule("GJB10157.9.1.1"), "netlist multi-driver net maps to GJB10157.9.1.1");
}

void testRulesetIoAndDecoupledSeverity(const std::filesystem::path& dir) {
    check(fpga::analysis::clauseIdToXmlTag("GJB10157.5.1.1") == "GJB10157_VLOG_5_1_1_NUM",
          "clauseIdToXmlTag converts GJB10157 clause");
    check(fpga::analysis::xmlTagToClauseId("GJB9765_VHDL_4_10_c_NUM") == "GJB9765.4.10.c",
          "xmlTagToClauseId converts GJB9765 tag");

    fpga::analysis::RulesetProfile prof;
    prof.name = "custom_review";
    prof.standardId = "GJB10157-2021";
    prof.rules["GJB10157.5.1.1"] = {false, fpga::analysis::Severity::Suggestion};
    prof.rules["GJB10157.9.1.4"] = {true, fpga::analysis::Severity::Warning};
    prof.rules["GJB9765.4.10.c"] = {true, fpga::analysis::Severity::Error};

    for (const auto& ext : std::vector<std::string>{".toml", ".json", ".xml"}) {
        const auto file = dir / ("ruleset_rt" + ext);
        std::string err;
        check(fpga::analysis::saveRulesetFile(file, prof, &err), "saveRulesetFile succeeds for " + ext);
        const auto loaded = fpga::analysis::loadRulesetFile(file, &err);
        check(loaded.has_value(), "loadRulesetFile succeeds for " + ext);
        if (loaded) {
            check(loaded->rules.contains("GJB10157.5.1.1") && !loaded->rules.at("GJB10157.5.1.1").enabled,
                  ext + " preserves disabled state");
            check(loaded->rules.contains("GJB10157.9.1.4") &&
                      loaded->rules.at("GJB10157.9.1.4").severity == fpga::analysis::Severity::Warning,
                  ext + " preserves decoupled severity override");
        }
    }

    // Verify CLI --ruleset applies custom severity override on real Verilog source
    const auto dut = dir / "rs_dut.v";
    writeFile(dut,
        "module rs_dut(input wire clk, input wire d, output reg q);\n"
        "    always @(posedge clk) q = d;\n"
        "endmodule\n");
    const auto tomlPath = dir / "ruleset_rt.toml";
    const std::string rsStr = tomlPath.string();
    const std::string dutStr = dut.string();
    std::ostringstream out, errStream;
    const std::vector<std::string_view> cliArgs{
        "--standard", "gjb10157", "--ruleset", rsStr, "--format", "json", "--fail-on", "none", dutStr
    };
    const int rc = fpga::cli::run(cliArgs, out, errStream);
    check(rc == 0, "CLI --ruleset exits 0");
    check(out.str().find("\"ruleId\":\"R-10-4\",\"severity\":\"warning\"") != std::string::npos,
          "CLI --ruleset overrides R-10-4 severity from error to warning");
}

void testFactLayersSnippetsAndGjb9765_4_10_g(const std::filesystem::path& dir) {
    // Every single one of the 222 rules must have a non-empty fact layer
    for (const auto& entry : fpga::analysis::standardRuleInventory()) {
        check(!fpga::analysis::standardRuleFactLayer(entry.clauseId).empty(),
              "fact layer non-empty for " + std::string(entry.clauseId));
    }
    const auto [bad, good] = fpga::analysis::findStandardRuleCodeSnippets("GJB10157.7.2.1");
    check(!bad.empty() && !good.empty(), "code snippets present for GJB10157.7.2.1");

    // Positive & Negative test for GJB9765.4.10.g (achieving 222 / 222 = 100% rule test coverage!)
    const auto badVhdl = dir / "gjb9765_4_10_g_bad.vhd";
    writeFile(badVhdl,
        "library ieee;\n"
        "use ieee.std_logic_1164.all;\n"
        "entity rst_gen_bad is\n"
        "  port (clk : in std_logic; ext_rst : in std_logic; d : in std_logic; q : out std_logic);\n"
        "end entity;\n"
        "architecture rtl of rst_gen_bad is\n"
        "  signal int_rst : std_logic;\n"
        "begin\n"
        "  int_rst <= ext_rst and d;\n"
        "  process(clk, int_rst) begin\n"
        "    if int_rst = '1' then q <= '0';\n"
        "    elsif rising_edge(clk) then q <= d;\n"
        "    end if;\n"
        "  end process;\n"
        "end architecture;\n");

    const auto goodVhdl = dir / "gjb9765_4_10_g_good.vhd";
    writeFile(goodVhdl,
        "library ieee;\n"
        "use ieee.std_logic_1164.all;\n"
        "entity rst_gen_good is\n"
        "  port (clk : in std_logic; ext_rst : in std_logic; d : in std_logic; q : out std_logic);\n"
        "end entity;\n"
        "architecture rtl of rst_gen_good is\n"
        "  signal int_rst_raw : std_logic;\n"
        "  signal int_rst_buf : std_logic;\n"
        "begin\n"
        "  int_rst_raw <= ext_rst and d;\n"
        "  u_bufg : BUFG port map (I => int_rst_raw, O => int_rst_buf);\n"
        "  process(clk, int_rst_buf) begin\n"
        "    if int_rst_buf = '1' then q <= '0';\n"
        "    elsif rising_edge(clk) then q <= d;\n"
        "    end if;\n"
        "  end process;\n"
        "end architecture;\n");

    fpga::analysis::AnalysisOptions vhdlOpts;
    vhdlOpts.standardId = "GJB9765-2020";
    vhdlOpts.blackBoxes = {"BUFG"};
    const auto badRes = fpga::analysis::Analyzer(vhdlOpts).analyzePaths({badVhdl});
    const auto goodRes = fpga::analysis::Analyzer(vhdlOpts).analyzePaths({goodVhdl});
    const bool hitBad = std::ranges::any_of(badRes.violations, [](const auto& v) {
        return v.ruleId == "GJB9765.4.10.g";
    });
    const bool hitGood = std::ranges::any_of(goodRes.violations, [](const auto& v) {
        return v.ruleId == "GJB9765.4.10.g";
    });
    check(hitBad, "GJB9765.4.10.g triggers on unbuffered internally generated VHDL async reset");
    check(!hitGood, "GJB9765.4.10.g does not false-trigger when buffered through BUFG");
}

void testWhiteboxBlackboxHierarchyXml(const std::filesystem::path& dir) {
    const auto sub = dir / "sub_wb.v";
    const auto top = dir / "top_wb.v";
    writeFile(sub, "module sub_wb(input wire clk, input wire d, output reg q); always @(posedge clk) q <= d; endmodule\n");
    writeFile(top,
        "module top_wb(input wire clk, input wire d, output wire q);\n"
        "    wire clk_buf;\n"
        "    BUFG u_bb (.I(clk), .O(clk_buf));\n"
        "    sub_wb u_wb (.clk(clk_buf), .d(d), .q(q));\n"
        "endmodule\n");

    fpga::analysis::AnalysisOptions opts;
    opts.standardId = "GJB10157-2021";
    opts.blackBoxes = {"BUFG"};
    const auto res = fpga::analysis::Analyzer(opts).analyzePaths({sub, top});
    const auto xml = fpga::report::renderHierarchyXml(res);
    check(xml.find("celltype=\"top_wb\"") != std::string::npos &&
          xml.find("whitebox=\"true\"") != std::string::npos,
          "hierarchy.xml marks top_wb as whitebox");
    check(xml.find("celltype=\"BUFG\"") != std::string::npos &&
          xml.find("blackbox=\"true\"") != std::string::npos,
          "hierarchy.xml marks BUFG instance as blackbox");
    check(xml.find("celltype=\"sub_wb\"") != std::string::npos,
          "hierarchy.xml includes resolved whitebox submodule sub_wb");
}

} // namespace

int main() {
    const auto root = std::filesystem::temp_directory_path() / "fpga_v2_3_industrial_tests";
    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    std::filesystem::create_directories(root, ec);

    testYosysRtlilNetlistEnhancement();
    testRulesetIoAndDecoupledSeverity(root);
    testFactLayersSnippetsAndGjb9765_4_10_g(root);
    testWhiteboxBlackboxHierarchyXml(root);

    std::filesystem::remove_all(root, ec);
    if (gFailures != 0) {
        std::cerr << gFailures << " v2.3 industrial check(s) failed.\n";
        return 1;
    }
    return 0;
}
