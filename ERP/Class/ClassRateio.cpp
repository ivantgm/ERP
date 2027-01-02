#include "ClassRateio.h"
#include "ClassException.h"
#include "ClassNotaFiscal.h"
#include "Util.h"
#include <wx/tokenzr.h>
#include <algorithm>
#include <set>

using Json = ClassRateio::Json;
using Caminho = Json::json_pointer;

static Decimal Numero(const Json& registro, const char* campo)
{
    return Decimal::DoJson(registro.at(campo));
}

static Json OuVazio(const Decimal& valor)
{
    return valor.Sinal() == 0 ? Json() : valor.Json();
}

// Nomes separados por virgula, em "rateados" da nota e em "mudou" do item.
static std::set<std::string> LerNomes(const Json& texto)
{
    std::set<std::string> nomes;
    wxStringTokenizer partes(TextoDoJson(texto), ",");
    while (partes.HasMoreTokens()) {
        nomes.insert(partes.GetNextToken().utf8_string());
    }
    return nomes;
}

static Json JuntarNomes(const std::set<std::string>& nomes)
{
    std::string texto;
    for (const std::string& nome : nomes) {
        texto += (texto.empty() ? "" : ",") + nome;
    }
    return texto;
}

bool ClassRateio::MudouNoTotal(Json& registro, const Caminho& campo) const
{
    for (const Valor& valor : valores) {
        if (campo != Caminho("/valores/" + valor.no_total)) {
            continue;
        }
        std::set<std::string> rateados = LerNomes(registro.at("rateados"));
        if (TextoDoJson(registro.at(campo)).empty()) { // apagou: a parte que ele tinha dado a cada item sai junto
            rateados.erase(valor.no_total);
            for (Json& item : registro.at("itens")) {
                item[valor.no_item] = nullptr;
            }
        }
        else {
            rateados.insert(valor.no_total);
        }
        registro["rateados"] = JuntarNomes(rateados);
        return true;
    }
    return false;
}

bool ClassRateio::MudouNoItem(Json& item, const Caminho& campo) const
{
    for (const Valor& valor : valores) {
        if (campo == valor.no_item) {
            std::set<std::string> nomes = LerNomes(item.at("mudou"));
            nomes.insert(valor.no_total);
            item["mudou"] = JuntarNomes(nomes);
            return true;
        }
    }
    return false;
}

std::vector<Decimal> ClassRateio::Dividir(const Json& itens, const Decimal& total)
{
    std::vector<Decimal> partes;
    Decimal soma, acumulado, dividido;
    for (const Json& item : itens) {
        soma += Numero(item, "valor_total");
    }
    for (size_t i = 0; i < itens.size(); i++) {
        acumulado += Numero(itens[i], "valor_total");
        const Decimal ate_aqui = (i + 1 == itens.size() ? total : soma > 0 ? total * acumulado / soma : Decimal()).Arredondar(2);
        partes.push_back(ate_aqui - dividido);
        dividido = ate_aqui;
    }
    return partes;
}

void ClassRateio::Calcular(Json& registro) const
{
    Json& itens = registro.at("itens");
    Json& totais = registro.at("valores");
    std::set<std::string> rateados = LerNomes(registro.at("rateados"));
    Decimal produtos;
    for (Json& item : itens) {
        for (const std::string& nome : LerNomes(item.at("mudou"))) {
            rateados.erase(nome);
        }
        item["mudou"] = "";
        if (TextoDoJson(item.at("valor_total")).empty()) {
            item["valor_total"] = ClassNotaFiscal::TotalDoItem(item.at("quantidade"), item.at("valor_unitario"));
        }
        item["quantidade_estoque"] = OuVazio((Numero(item, "quantidade") * Numero(item, "fator")).Arredondar(3));
        produtos += Numero(item, "valor_total");
    }
    registro["rateados"] = JuntarNomes(rateados);

    Decimal total = produtos;
    for (const Valor& valor : valores) {
        Decimal soma;
        if (rateados.count(valor.no_total) > 0) {
            soma = Decimal::DoJson(totais.at(valor.no_total));
            const std::vector<Decimal> partes = Dividir(itens, soma);
            for (size_t i = 0; i < itens.size(); i++) {
                itens[i][valor.no_item] = OuVazio(partes[i]);
            }
        }
        else {
            for (const Json& item : itens) {
                soma += Decimal::DoJson(item.at(valor.no_item));
            }
            totais[valor.no_total] = OuVazio(soma);
        }
        total += valor.diminui ? -soma : soma;
    }
    totais["v_produtos"] = produtos.Arredondar(2).Json();
    totais["v_total"] = total.Arredondar(2).Json();
}

void ClassRateio::CalcularItem(Json registro, Json& item, const std::function<void(Json&)>& calcular)
{
    Json& itens = registro.at("itens");
    const Json& posicao = item.at("posicao");
    auto este = std::find_if(itens.begin(), itens.end(), [&](const Json& outro) { return !posicao.is_null() && outro.at("posicao") == posicao; });
    if (este == itens.end()) {
        itens.push_back(item);
        este = itens.end() - 1;
    }
    else {
        *este = item;
    }
    const size_t indice = este - itens.begin();
    const Json mudou = item.at("mudou"); // continua ate ele ser salvo
    calcular(registro);
    item = registro.at("itens").at(indice);
    item["mudou"] = mudou;
}

void ClassRateio::Conferir(const Json& registro) const
{
    for (const Valor& valor : valores) {
        if (Decimal::DoJson(registro.at("valores").at(valor.no_total)).Sinal() < 0) {
            throw CampoException(L"O valor não pode ser menor que zero.", "/valores/" + valor.no_total);
        }
    }
}
