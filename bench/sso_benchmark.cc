#include <ps-requester.h>
#include <ps-signer.h>
#include <ps-verifier.h>

#include <charconv>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <tuple>
#include <utility>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;
using Attributes = std::vector<std::tuple<std::string, bool>>;

struct Sample {
  std::int64_t user_duration_ns;
  std::int64_t rp_duration_ns;
};

struct LoginFixture {
  PSRequester user;
  PSVerifier rp;
  PSCredential credential;
  Attributes attributes;
};

volatile std::uint64_t correctness_sink = 0;

std::string
associated_data(const char* prefix, std::size_t iteration)
{
  return std::string("el-passo-sso:") + prefix + ":" + std::to_string(iteration);
}

std::int64_t
elapsed_ns(const Clock::time_point& begin, const Clock::time_point& end)
{
  return std::chrono::duration_cast<std::chrono::nanoseconds>(end - begin).count();
}

void
require(bool condition, const char* message)
{
  if (!condition) {
    throw std::runtime_error(message);
  }
}

LoginFixture
issue_login_credential()
{
  initPairing();
  G1 g;
  G2 gg;
  hashAndMapToG1(g, "abc");
  hashAndMapToG2(gg, "edf");
  PSSigner idp(3, g, gg);
  const PSPubKey public_key = idp.key_gen();

  PSRequester user(public_key);
  PSVerifier rp(public_key);
  Attributes attributes = {
    std::make_tuple("s", true),
    std::make_tuple("gamma", true),
    std::make_tuple("tp", false),
  };
  const std::vector<std::string> all_attributes = {"s", "gamma", "tp"};
  const std::string issuance_data = "el-passo-credential-issuance";
  const auto request = user.el_passo_request_id(attributes, issuance_data);
  PSCredential blinded_credential;
  require(idp.el_passo_provide_id(request, issuance_data, blinded_credential),
          "credential issuance failed");
  PSCredential credential = user.unblind_credential(blinded_credential);
  require(user.verify(credential, all_attributes), "issued credential is invalid");
  return {std::move(user), std::move(rp), std::move(credential), std::move(attributes)};
}

std::vector<Sample>
measure_logins(const LoginFixture& fixture, std::size_t iterations, std::size_t warmup)
{
  const auto& [user, rp, credential, attributes] = fixture;
  const std::string service_name = "service";

  // Warm up both roles serially. Every warmup proof is verified as well.
  for (std::size_t i = 0; i < warmup; ++i) {
    const std::string data = associated_data("warmup", i);
    const IdProof proof =
        user.el_passo_prove_id_without_id_retrieval(credential, attributes, data, service_name);
    const bool valid = rp.el_passo_verify_id_without_id_retrieval(proof, data, service_name);
    require(valid, "RP rejected a warmup proof");
    correctness_sink += valid ? 1U : 0U;
  }

  std::vector<Sample> samples;
  samples.reserve(iterations);

  for (std::size_t i = 0; i < iterations; ++i) {
    const std::string data = associated_data("measured", i);

    // User: generate the proof for this login.
    const auto user_begin = Clock::now();
    const IdProof proof =
        user.el_passo_prove_id_without_id_retrieval(credential, attributes, data, service_name);
    const auto user_end = Clock::now();

    // RP: verify the proof produced by the User above.
    const auto rp_begin = Clock::now();
    const bool valid = rp.el_passo_verify_id_without_id_retrieval(proof, data, service_name);
    const auto rp_end = Clock::now();

    require(valid, "RP rejected a measured proof");
    correctness_sink += valid ? 1U : 0U;
    samples.push_back({elapsed_ns(user_begin, user_end), elapsed_ns(rp_begin, rp_end)});
  }

  require(correctness_sink == warmup + iterations, "proof validity accounting failed");
  return samples;
}

std::size_t
parse_count(const char* text, const char* name, bool allow_zero)
{
  const std::string value(text);
  if (value.empty()) {
    throw std::invalid_argument(std::string(name) + " must not be empty");
  }

  std::size_t result = 0;
  const char* const begin = value.data();
  const char* const end = begin + value.size();
  const auto parsed = std::from_chars(begin, end, result);
  if (parsed.ec != std::errc() || parsed.ptr != end || (!allow_zero && result == 0)) {
    throw std::invalid_argument(std::string(name) + " must be " +
                                (allow_zero ? "a non-negative" : "a positive") +
                                " decimal integer");
  }
  return result;
}

void
write_results(const std::string& output_path,
              std::size_t iterations,
              std::size_t warmup,
              const std::vector<Sample>& samples)
{
  const std::string temporary_path = output_path + ".tmp";
  std::ofstream output(temporary_path, std::ios::out | std::ios::trunc);
  if (!output) {
    throw std::runtime_error("cannot open result file: " + temporary_path);
  }

  output << "{\"type\":\"run\",\"system\":\"el_passo\",\"phase\":\"SSO\""
         << ",\"iterations\":" << iterations << ",\"warmup\":" << warmup
         << ",\"attributes\":3,\"id_retrieval\":false,\"clock\":\"steady_clock\"}\n";
  output << "{\"type\":\"role\",\"system\":\"el_passo\",\"phase\":\"SSO\","
            "\"role\":\"IdP\",\"status\":\"n/a\",\"reason\":\"Identity provider is not involved "
            "in sign-on\"}\n";

  for (std::size_t i = 0; i < samples.size(); ++i) {
    output << "{\"type\":\"sample\",\"system\":\"el_passo\",\"phase\":\"SSO\","
           << "\"iteration\":" << i
           << ",\"role\":\"User\",\"duration_ns\":" << samples[i].user_duration_ns << "}\n";
  }
  for (std::size_t i = 0; i < samples.size(); ++i) {
    output << "{\"type\":\"sample\",\"system\":\"el_passo\",\"phase\":\"SSO\","
           << "\"iteration\":" << i
           << ",\"role\":\"RP\",\"duration_ns\":" << samples[i].rp_duration_ns << "}\n";
  }

  output.close();
  if (!output) {
    throw std::runtime_error("cannot write result file: " + temporary_path);
  }
  if (std::rename(temporary_path.c_str(), output_path.c_str()) != 0) {
    throw std::runtime_error("cannot rename result file to: " + output_path);
  }
}

}  // namespace

int
main(int argc, char* argv[])
{
  if (argc != 4) {
    std::cerr << "Usage: " << argv[0] << " ITERATIONS WARMUP OUTPUT_FILE\n";
    return 2;
  }

  try {
    const std::size_t iterations = parse_count(argv[1], "ITERATIONS", false);
    const std::size_t warmup = parse_count(argv[2], "WARMUP", true);
    const std::string output_path(argv[3]);

    const LoginFixture fixture = issue_login_credential();
    const auto samples = measure_logins(fixture, iterations, warmup);

    // No result file is touched until every measured proof has passed.
    write_results(output_path, iterations, warmup, samples);
    std::cerr << "Wrote " << samples.size() << " SSO iterations to " << output_path << '\n';
    return 0;
  } catch (const std::exception& error) {
    std::cerr << "el_passo benchmark failed: " << error.what() << '\n';
    return 1;
  }
}
