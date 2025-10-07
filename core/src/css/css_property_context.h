#pragma once

namespace css {

    // Context used to work out the computed value and used value of a property.
    struct property_context
    {
        // Element width
        float width{ 0 };
        // Element height
        float height{ 0 };
        // font params, ex size, em size, line height
        float ex{ 0 };
        float em{ 0 };
        float lh{ 0 };
        float cap{ 0 };
        float ch{ 0 };
        float ic{ 0 };
        float rem{ 0 };
        float rlh{ 0 };
        float vw{ 0 };
        float vh{ 0 };
        float vi{ 0 };
        float vb{ 0 };
        float vmin{ 0 };
        float vmax{ 0 };
    };

}
