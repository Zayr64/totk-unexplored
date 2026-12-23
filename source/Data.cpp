#include "Data.h"

#include <cstdlib>
#include <fstream>
#include <iterator>
#include <sstream>

#include <json.hpp>

namespace
{
    using Json = nlohmann::json;

    std::vector<Data::Object> s_Objects;

    // The lists of the file, in the order of ObjectType
    const char* const Lists[] = {"hidden_koroks", "carry_koroks", "shrines", "lightroots", "caves", "bubbuls", "wells",
                                 "chasms", "locations", "hinoxes", "taluses", "moldugas", "flux_constructs", "froxes",
                                 "gleeoks", "sages_wills", "old_maps", "addison_signposts", "schema_stones",
                                 "yiga_schematics"};
    static_assert(sizeof(Lists) / sizeof(Lists[0]) == Data::FileTypeCount, "Every type of the file has a list");

    // The app is built without exceptions: everything is looked at before it is read.
    bool ReadPoint(const Json& entry, const char* key, Data::Point& out)
    {
        if (!entry.is_object())
            return false;
        const auto point = entry.find(key);
        if (point == entry.end() || !point->is_object())
            return false;
        float* const values[] = {&out.x, &out.height, &out.z};
        const char* const names[] = {"x", "y", "z"};
        for (int i = 0; i < 3; ++i)
        {
            const auto value = point->find(names[i]);
            if (value == point->end() || !value->is_number())
                return false;
            *values[i] = value->get<float>();
        }
        return true;
    }

    uint32_t ReadHash(const Json& entry, const char* key)
    {
        const auto value = entry.find(key);
        return value != entry.end() && value->is_number_unsigned() ? value->get<uint32_t>() : 0;
    }

    std::string ReadText(const Json& entry, const char* key)
    {
        const auto value = entry.find(key);
        return value != entry.end() && value->is_string() ? value->get<std::string>() : std::string();
    }

    bool ReadObject(const Json& entry, Data::ObjectType type, Data::Object& out)
    {
        out.type = type;
        out.flag = ReadHash(entry, "completion_hash");
        out.flag2 = ReadHash(entry, "completion_hash2");
        const std::string guid = ReadText(entry, "guid_hash");
        out.guid = guid.empty() ? 0 : std::strtoull(guid.c_str(), nullptr, 10);
        if ((out.flag == 0) == (out.guid == 0) || !ReadPoint(entry, "position", out.position))
            return false;

        const std::string layer = ReadText(entry, "layer");
        out.layer = layer == "Sky"      ? Data::Layer::Sky
                    : layer == "Surface" ? Data::Layer::Surface
                    : layer == "Depths"  ? Data::Layer::Depths
                                         : Data::LayerForHeight(out.position.height);

        const bool korok = type == Data::ObjectType::HiddenKorok || type == Data::ObjectType::CarryKorok;
        out.name = ReadText(entry, korok ? "type" : "display_name");
        const auto path = entry.find("path");
        if (path == entry.end() || path->is_null())
            return true;
        if (!path->is_object())
            return false;
        const auto flowers = path->find("flowers");
        if (flowers == path->end())
        {
            out.path.resize(2);
            return ReadPoint(*path, "start", out.path[0]) && ReadPoint(*path, "end", out.path[1]);
        }
        if (!flowers->is_array())
            return false;
        for (const Json& flower : *flowers)
        {
            out.path.emplace_back();
            if (!ReadPoint(flower, "position", out.path.back()))
                return false;
        }
        return true;
    }
}

Data::Layer Data::LayerForHeight(float height)
{
    return height >= 750.0f ? Layer::Sky : height < -50.0f ? Layer::Depths : Layer::Surface;
}

const std::vector<Data::Object>& Data::Objects()
{
    return s_Objects;
}

void Data::Add(std::vector<Object> objects)
{
    s_Objects.insert(s_Objects.end(), std::make_move_iterator(objects.begin()), std::make_move_iterator(objects.end()));
}

bool Data::Load(const std::string& path, std::string& error)
{
    s_Objects.clear();
    std::ifstream file(path, std::ios::binary);
    std::ostringstream text;
    if (!file.is_open() || !(text << file.rdbuf()))
    {
        error = "could not read " + path;
        return false;
    }
    const Json data = Json::parse(text.str(), nullptr, false);
    if (data.is_discarded() || !data.is_object())
    {
        error = path + " is not whole";
        return false;
    }
    for (int type = 0; type < FileTypeCount; ++type)
    {
        const auto list = data.find(Lists[type]);
        if (list == data.end() || !list->is_array() || list->empty())
        {
            error = std::string("no list of ") + Lists[type];
            s_Objects.clear();
            return false;
        }
        for (const Json& entry : *list)
        {
            Object object;
            if (!entry.is_object() || !ReadObject(entry, static_cast<ObjectType>(type), object))
            {
                error = std::string("a bad entry in ") + Lists[type];
                s_Objects.clear();
                return false;
            }
            s_Objects.push_back(std::move(object));
        }
    }
    return true;
}
