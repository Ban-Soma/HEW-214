#pragma once

// Lives across scene transitions; reset only when a new game starts.
struct ResultData
{
    bool isClear = false;
    bool finished = false;
    float playTime = 0.0f;
    int damageCount = 0;
    int maxCombo = 0;
    int killCount = 0;
    int blinkCount = 0;
    int overheatCount = 0;
};

class ResultStorage
{
public:
    static ResultData& Get()
    {
        static ResultData data;
        return data;
    }
    static void Reset() { Get() = ResultData{}; }
};
