#pragma once

#include "ClassDatabase.h"
#include <nlohmann/json.hpp>
#include <string>
#include <utility>
#include <vector>

// Conferencias dos cadastros fiscais: periodos em que cada registro vale, percentuais e
// inscricoes. As datas sao as do JSON, em ISO, e o fim vazio quer dizer sem prazo.

// Lanca CampoException se o fim for antes do inicio.
void ConferirVigencia(const nlohmann::ordered_json& inicio, const nlohmann::ordered_json& fim, const std::string& campo);

bool PeriodosSeCruzam(const nlohmann::ordered_json& inicio, const nlohmann::ordered_json& fim,
    const nlohmann::ordered_json& outro_inicio, const nlohmann::ordered_json& outro_fim);

// Data do JSON no formato da tela.
wxString DataNaTela(const nlohmann::ordered_json& data);

// Lanca CampoException se outro registro da tabela, nesta condicao, valer em algum dia do periodo
// deste. A tabela tem vigencia_inicio e vigencia_fim. "de_quem" completa a mensagem.
void ConferirPeriodoLivre(ClassDatabase& database, const wxString& tabela, const wxString& condicao,
    const nlohmann::ordered_json& registro, const wxString& de_quem);

// Cada campo, com o nome para a mensagem, precisa estar vazio ou ser de 0 a 100.
void ConferirPercentuais(const nlohmann::ordered_json& registro, const std::vector<std::pair<std::string, wxString>>& campos);

bool SoNumeros(const wxString& texto);

// Tira os pontos, tracos, barras e espacos da inscricao, e confere se sobraram so numeros, nesta
// quantidade. Vazia pode. Lanca CampoException.
std::string AcertarInscricao(const nlohmann::ordered_json& valor, size_t minimo, size_t maximo, const wxString& nome, const std::string& campo);

// Lista de NCM, inteiros ou so o comeco, de 2 a 8 numeros. Aceita os pontos e qualquer separador, e
// devolve so com os numeros, separados por espaco. Vazia pode. Lanca CampoException.
std::string AcertarNCMs(const nlohmann::ordered_json& valor, const std::string& campo);
