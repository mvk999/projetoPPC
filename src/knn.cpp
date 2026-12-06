#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>
#include <omp.h>

namespace {

constexpr std::size_t tamanho_janela = 16;
constexpr std::size_t quantidade_vizinhos = 8;
constexpr int total_rodadas = 10;
using Window = std::array<double, tamanho_janela>;

// Cada observação guarda o instante do candle e seu preço de fechamento.
struct Observation {
    std::int64_t instante_ms;
    double preco_fechamento;
};

// Os 16 retornos anteriores formam a entrada. O retorno seguinte é o alvo.
struct Sample {
    Window janela;
    double retorno_alvo;
};

struct Data {
    std::vector<Sample> historico;
    std::vector<Sample> consultas;
    std::vector<std::int64_t> instantes_consultas_ms;
};

std::vector<Observation> read_prices(const char* caminho_csv) {
    std::ifstream csv_precos(caminho_csv);
    std::string linha_csv;
    if (!std::getline(csv_precos, linha_csv) || linha_csv != "timestamp_ms,close") {
        throw std::runtime_error("CSV esperado: timestamp_ms,close");
    }
    std::vector<Observation> precos;
    while (std::getline(csv_precos, linha_csv)) {
        const auto separador = linha_csv.find(',');
        if (separador == std::string::npos) {
            throw std::runtime_error("linha inválida no CSV");
        }
        std::int64_t instante_ms{};
        const auto fim_instante = linha_csv.data() + separador;
        const auto leitura_instante = std::from_chars(linha_csv.data(), fim_instante, instante_ms);
        const auto texto_preco = linha_csv.substr(separador + 1);
        std::size_t caracteres_preco_lidos{};
        const double preco_fechamento = std::stod(texto_preco, &caracteres_preco_lidos);
        if (leitura_instante.ec != std::errc{} || leitura_instante.ptr != fim_instante ||
            instante_ms < 0 || caracteres_preco_lidos != texto_preco.size() ||
            !std::isfinite(preco_fechamento) || preco_fechamento <= 0) {
            throw std::runtime_error("timestamp ou fechamento inválido");
        }
        if (!precos.empty() && instante_ms - precos.back().instante_ms != 1000) {
            throw std::runtime_error("a série deve ser contínua com intervalo de 1 s");
        }
        precos.push_back({instante_ms, preco_fechamento});
    }
    return precos;
}

Data make_samples(const std::vector<Observation>& precos,
                  std::size_t tamanho_historico,
                  std::size_t quantidade_consultas) {
    if (precos.size() < 2 * tamanho_janela + 1 ||
        quantidade_consultas > precos.size() - 2 * tamanho_janela - 1 ||
        tamanho_historico > precos.size() - quantidade_consultas - 2 * tamanho_janela - 1 ||
        tamanho_historico < quantidade_vizinhos) {
        throw std::runtime_error("tamanho insuficiente para histórico, separação e consultas");
    }

    std::vector<double> retornos_logaritmicos(precos.size());
    for (std::size_t indice_retorno = 1; indice_retorno < precos.size(); ++indice_retorno) {
        retornos_logaritmicos[indice_retorno] = std::log(precos[indice_retorno].preco_fechamento)
                                  - std::log(precos[indice_retorno - 1].preco_fechamento);
    }

    auto montar_amostra = [&](std::size_t indice_alvo) {
        Sample amostra{};
        std::copy_n(retornos_logaritmicos.begin() + (indice_alvo - tamanho_janela),
                    tamanho_janela, amostra.janela.begin());
        amostra.retorno_alvo = retornos_logaritmicos[indice_alvo];
        return amostra;
    };

    // O histórico termina antes do primeiro retorno usado como entrada no teste.
    const auto primeiro_alvo_consulta = precos.size() - quantidade_consultas;
    const auto fim_exclusivo_historico = primeiro_alvo_consulta - tamanho_janela;

    Data amostras;
    amostras.historico.reserve(tamanho_historico);
    amostras.consultas.reserve(quantidade_consultas);
    amostras.instantes_consultas_ms.reserve(quantidade_consultas);

    for (auto indice_retorno = fim_exclusivo_historico - tamanho_historico;
         indice_retorno < fim_exclusivo_historico; ++indice_retorno) {
        amostras.historico.push_back(montar_amostra(indice_retorno));
    }

    for (auto indice_retorno = primeiro_alvo_consulta; indice_retorno < precos.size(); ++indice_retorno) {
        amostras.consultas.push_back(montar_amostra(indice_retorno));
        amostras.instantes_consultas_ms.push_back(precos[indice_retorno].instante_ms);
    }
    return amostras;
}

struct Neighbor {
    double distancia_quadrada;
    std::size_t indice_historico;

    bool operator<(const Neighbor& outro) const {
        return std::tie(distancia_quadrada, indice_historico)
             < std::tie(outro.distancia_quadrada, outro.indice_historico);
    }
};

double predict(const Window& janela_consulta, const std::vector<Sample>& historico) {
    std::array<Neighbor, quantidade_vizinhos> vizinhos_mais_proximos{};
    auto fim_heap = vizinhos_mais_proximos.begin();

    // A raiz do heap guarda o vizinho mais distante entre os selecionados.
    for (std::size_t indice_historico = 0; indice_historico < historico.size(); ++indice_historico) {
        double distancia_quadrada = 0;
        for (std::size_t indice_janela = 0; indice_janela < tamanho_janela; ++indice_janela) {
            const double diferenca = janela_consulta[indice_janela]
                                    - historico[indice_historico].janela[indice_janela];
            distancia_quadrada += diferenca * diferenca;
        }

        const Neighbor candidato{distancia_quadrada, indice_historico};
        if (fim_heap != vizinhos_mais_proximos.end()) {
            *fim_heap++ = candidato;
            std::push_heap(vizinhos_mais_proximos.begin(), fim_heap);
        } else if (candidato < vizinhos_mais_proximos.front()) {
            std::pop_heap(vizinhos_mais_proximos.begin(), fim_heap);
            *(fim_heap - 1) = candidato;
            std::push_heap(vizinhos_mais_proximos.begin(), fim_heap);
        }
    }

    double soma_retornos_alvo = 0;
    for (const auto& vizinho : vizinhos_mais_proximos) {
        soma_retornos_alvo += historico[vizinho.indice_historico].retorno_alvo;
    }
    return soma_retornos_alvo / quantidade_vizinhos;
}

void sequential(const Data& amostras, std::vector<double>& previsoes) {
    for (std::size_t indice_consulta = 0; indice_consulta < amostras.consultas.size(); ++indice_consulta) {
        previsoes[indice_consulta] = predict(amostras.consultas[indice_consulta].janela, amostras.historico);
    }
}

void parallel(const Data& amostras, std::vector<double>& previsoes, int threads_solicitadas) {
    int threads_criadas = 0;
    const auto quantidade_consultas = static_cast<std::int64_t>(amostras.consultas.size());

    #pragma omp parallel default(none) shared(amostras, previsoes, threads_criadas, quantidade_consultas) num_threads(threads_solicitadas)
    {
        if (omp_get_thread_num() == 0) {
            threads_criadas = omp_get_num_threads();
        }

        // Cada iteração lê o histórico e escreve apenas na sua posição de saída.
        #pragma omp for schedule(static)
        for (std::int64_t indice_consulta = 0; indice_consulta < quantidade_consultas; ++indice_consulta) {
            previsoes[indice_consulta] =
                predict(amostras.consultas[indice_consulta].janela, amostras.historico);
        }
    }

    if (threads_criadas != threads_solicitadas) {
        throw std::runtime_error("OpenMP criou menos threads que o solicitado");
    }
}

std::size_t positive(const char* argumento) {
    const std::string texto(argumento);
    std::size_t numero{};
    const auto leitura_numero = std::from_chars(texto.data(), texto.data() + texto.size(), numero);
    if (leitura_numero.ec != std::errc{} || leitura_numero.ptr != texto.data() + texto.size() || numero == 0) {
        throw std::runtime_error("tamanho deve ser um inteiro positivo");
    }
    return numero;
}

} // namespace

int main(int quantidade_argumentos, char** argumentos) {
    if (quantidade_argumentos != 6) {
        std::cerr << "Uso: knn PREÇOS.csv HISTÓRICO CONSULTAS PREVISÕES.csv MAX_THREADS\n";
        return 2;
    }

    try {
        const auto tamanho_historico = positive(argumentos[2]);
        const auto quantidade_consultas = positive(argumentos[3]);
        const auto maximo_threads = positive(argumentos[5]);
        if (maximo_threads > 8 || (maximo_threads & (maximo_threads - 1))) {
            throw std::runtime_error("MAX_THREADS deve ser 1, 2, 4 ou 8");
        }

        const auto amostras = make_samples(read_prices(argumentos[1]), tamanho_historico, quantidade_consultas);
        omp_set_dynamic(0);
        std::vector<double> previsoes_referencia(quantidade_consultas), previsoes_atuais(quantidade_consultas);

        // A configuração 0 usa o laço sequencial, fora de uma região OpenMP.
        std::vector<int> configuracoes_threads{0};
        for (int quantidade_threads = 1;
             quantidade_threads <= static_cast<int>(maximo_threads); quantidade_threads *= 2) {
            configuracoes_threads.push_back(quantidade_threads);
        }

        // Uma passagem de aquecimento por configuração.
        sequential(amostras, previsoes_referencia);
        for (int quantidade_threads : configuracoes_threads) {
            if (quantidade_threads != 0) {
                parallel(amostras, previsoes_atuais, quantidade_threads);
                if (previsoes_atuais != previsoes_referencia) {
                    throw std::runtime_error("previsão paralela diverge no aquecimento");
                }
            }
        }

        std::ostream& csv_tempos = std::cout;
        csv_tempos << "historico,consultas,rodada,modo,threads,segundos\n"
                   << std::setprecision(17);

        // A semente fixa permite repetir a ordem usada no experimento.
        std::mt19937 gerador_embaralhamento(20240601);
        for (int rodada = 1; rodada <= total_rodadas; ++rodada) {
            std::shuffle(configuracoes_threads.begin(), configuracoes_threads.end(),
                         gerador_embaralhamento);

            for (int quantidade_threads : configuracoes_threads) {
                const auto tempo_inicio = std::chrono::steady_clock::now();
                if (quantidade_threads == 0) {
                    sequential(amostras, previsoes_atuais);
                } else {
                    parallel(amostras, previsoes_atuais, quantidade_threads);
                }
                const auto tempo_fim = std::chrono::steady_clock::now();

                // A comparação das saídas fica fora do intervalo medido.
                if (previsoes_atuais != previsoes_referencia) {
                    throw std::runtime_error("previsão diverge da execução sequencial");
                }

                csv_tempos << tamanho_historico << ',' << quantidade_consultas << ',' << rodada << ','
                           << (quantidade_threads == 0 ? "sequencial" : "openmp") << ','
                           << (quantidade_threads == 0 ? 1 : quantidade_threads) << ','
                           << std::chrono::duration<double>(tempo_fim - tempo_inicio).count() << '\n';
            }
        }

        std::ofstream csv_previsoes(argumentos[4]);
        csv_previsoes << "timestamp_ms,observado,knn\n" << std::setprecision(17);
        for (std::size_t indice_consulta = 0; indice_consulta < quantidade_consultas; ++indice_consulta) {
            csv_previsoes << amostras.instantes_consultas_ms[indice_consulta] << ','
                           << amostras.consultas[indice_consulta].retorno_alvo << ','
                           << previsoes_referencia[indice_consulta] << '\n';
        }
        csv_previsoes.close();
        if (!csv_previsoes || !csv_tempos) {
            throw std::runtime_error("erro ao gravar saída");
        }
    } catch (const std::exception& erro) {
        std::cerr << erro.what() << '\n';
        return 1;
    }
}
