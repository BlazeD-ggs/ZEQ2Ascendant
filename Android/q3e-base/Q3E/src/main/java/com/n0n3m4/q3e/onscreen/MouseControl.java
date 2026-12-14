package com.n0n3m4.q3e.onscreen;

import com.n0n3m4.q3e.Q3E;
import com.n0n3m4.q3e.Q3EControlView;
import com.n0n3m4.q3e.Q3EGlobals;
import com.n0n3m4.q3e.Q3EKeyCodes;
import com.n0n3m4.q3e.Q3EUtils;

import java.util.Arrays;

public class MouseControl implements TouchListener
{
    private final Q3EControlView view;
    private int lx;
    private int ly;
    private boolean clicked = false;
    private int accumulatedMovement = 0;

    // A short stationary touch in an Ascendant menu is a left click. Dragging
    // remains relative mouse movement, so the existing game cursor still works.
    private static final int MENU_TAP_MOVEMENT_LIMIT = 24;

    public MouseControl(Q3EControlView vw)
    {
        view = vw;
    }

    @Override
    public boolean onTouchEvent(int x, int y, int act)
    {
        if (act == 1)
        {
            clicked = true;
            lx = x;
            ly = y;
            accumulatedMovement = 0;
        }
        else if (act == -1)
        {
            if (clicked && !Q3E.callbackObj.notinmenu &&
                    accumulatedMovement <= MENU_TAP_MOVEMENT_LIMIT)
            {
                Q3E.sendKeyEvent(true, Q3EKeyCodes.KeyCodes.K_MOUSE1, 0);
                Q3E.sendKeyEvent(false, Q3EKeyCodes.KeyCodes.K_MOUSE1, 0);
            }
            clicked = false;
            lx = 0;
            ly = 0;
            accumulatedMovement = 0;
        }
        else
        {
            if(clicked)
            {
                int dx = x - lx;
                int dy = y - ly;
                accumulatedMovement += Math.abs(dx) + Math.abs(dy);
                Q3E.sendMotionEvent(dx, dy);
            }
            lx = x;
            ly = y;
        }
        return true;
    }

    @Override
    public boolean isInside(int x, int y)
    {
        return !clicked;
    }

    public int Type()
    {
        return Q3EGlobals.TYPE_MOUSE;
    }
}
