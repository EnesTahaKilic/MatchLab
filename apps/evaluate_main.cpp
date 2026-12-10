#include "ChronologicalEvaluator.h"
#include "CsvMatchReader.h"

#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {

void printMetrics(const char* label, const EvaluationMetrics& metrics) {
    std::cout << label << ": "
              << "matches=" << metrics.evaluatedMatches
              << ", log_loss=" << metrics.logLoss
              << ", brier_score=" << metrics.brierScore << '\n';
}

} // namespace

int main(int argc, char* argv[]) {
    const std::string path = argc > 1 ? argv[1] : "data/epl_2024-25.csv";
    try {
        std::ifstream input(path);
        if (!input) {
            throw std::runtime_error("Could not open CSV file: " + path);
        }
        const auto matches = CsvMatchReader::read(input);
        const ChronologicalEvaluation evaluation = ChronologicalEvaluator::evaluate(matches);
        std::cout << std::fixed << std::setprecision(4)
                  << "Chronological 80/20 evaluation\n"
                  << "matches before test window=" << evaluation.trainingCandidates
                  << ", test candidates=" << evaluation.testCandidates << '\n';
        printMetrics("Poisson team model", evaluation.poissonModel);
        printMetrics("League-average baseline", evaluation.leagueAverageBaseline);
        std::cout << "Result availability uses inferred next-local-midnight proxies.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Evaluation failed: " << error.what() << '\n';
        return 1;
    }
}
