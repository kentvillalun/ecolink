#pragma once

// GPIO command state only. The relay contacts have no feedback.
class PhysicalRelayOutput {
public:
    enum class Drive { Unknown, Input, OutputLow };

    bool begin();
    bool activate();
    bool release();
    Drive drive() const { return drive_; }

private:
    Drive drive_ = Drive::Unknown;
};
