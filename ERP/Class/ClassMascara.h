#pragma once

#include <wx/string.h>
#include <nlohmann/json.hpp>
#include <vector>

// Mascara de um campo da estrutura (ver ClassEstrutura). Ela so existe na tela: o que
// vai para o banco e o texto sem os sinais. A excecao e o campo com "gravar_mascara", como o
// numero da FCI, em que os sinais fazem parte do valor.
//
// - mascara: uma so. Encaixa enquanto a pessoa digita, e o valor precisa estar completo;
// - mascaras: varias. Vale a que tem a quantidade de caracteres do texto e, se nenhuma
//   servir, ele fica sem formatar;
// - tipo cpf-cnpj: 11 caracteres viram CPF, e 14, CNPJ, que tambem pode ter letras.
//
// Na mascara, 9 e um digito, A uma letra e * qualquer caractere.
class ClassMascara
{
public:
    using Json = nlohmann::ordered_json;

    ClassMascara(void) = default;
    explicit ClassMascara(const Json& no); // atributos do campo na estrutura

    bool Existe(void) const { return !mascaras.empty(); }
    // Tamanho do texto com a mascara, quando ela e uma so. 0 = pode variar.
    int Tamanho(void) const { return unica ? static_cast<int>(mascaras[0].length()) : 0; }

    wxString Digitar(const wxString& texto) const; // enquanto a pessoa digita
    wxString Mostrar(const wxString& texto) const; // com os sinais, se couber
    wxString Retirar(const wxString& texto) const; // sem os sinais
    wxString ParaBanco(const wxString& texto) const; // como e gravado: sem os sinais, ou com, se gravar_mascara

    // Lanca ERPException se o texto nao servir. Vazio sempre serve. "campo" e o nome dele.
    void Conferir(const wxString& texto, const wxString& campo) const;

private:
    std::vector<wxString> mascaras;
    bool unica = false;
    bool gravada = false;
    bool cpf_cnpj = false;
};
