#ifndef _CORE_MAP_H
#define _CORE_MAP_H

#include <nlohmann/json.hpp>
#include <string>
#include "location.h"


class Map final {
public:
    typedef ::Location::MapLocation::Shape LocationShape;
    typedef ::Location::MapLocation::Orientation LocationOrientation;

    static Map FromJSON(nlohmann::json& j);
    static Map FromJSON(nlohmann::json&& j);
    static Map FromJSONString(const std::string& json);

protected:
    int _locationSize=65;
    float _locationBorderThickness=8.0f;
    float _locationBorderStrength=-1.0f;
    LocationShape _locationShape = LocationShape::UNSPECIFIED;
    LocationOrientation _locationOrientation = LocationOrientation::UNSPECIFIED;
    std::string _img;

public:
    int getLocationSize() const { return _locationSize; }
    float getLocationBorderThickness() const { return _locationBorderThickness; }
    float getLocationBorderStrength() const { return _locationBorderStrength; }
    LocationShape getLocationShape() const
    {
        return _locationShape;
    }
    LocationOrientation getLocationOrientation() const
    {
        return _locationOrientation;
    }
    const std::string& getImage() const { return _img; } 
};

#endif // _CORE_MAP_H
