#pragma once

namespace FarmTouchGuide
{
    // Two short lines per action keep all instructions visible at the panel's native 800 x 540.
    struct FRow { const TCHAR* Input; const TCHAR* Action; const TCHAR* Detail; };
    struct FPage { const TCHAR* Title; FRow Rows[4]; const TCHAR* Tip; };
    constexpr FPage Pages[] = {
        {TEXT("Your first steps"), {
            {TEXT("Right trigger"), TEXT("Point the cyan ray at a button."),
             TEXT("Squeeze to select. Release before you select again.")},
            {TEXT("Right grip"), TEXT("Squeeze the side button to close this guide."),
             TEXT("With empty hands, squeeze again for the backpack.")},
            {TEXT("Left stick"), TEXT("Walk in the direction you look."),
             TEXT("Hold the left trigger as you move to sprint.")},
            {TEXT("Right stick"), TEXT("Flick left or right to turn 30 degrees."),
             TEXT("Let the stick return to center before the next turn.")}
        }, TEXT("Open Backpack and select Controls to read this guide again.")},
        {TEXT("Backpack and supplies"), {
            {TEXT("Left grip"), TEXT("Hold to check health, stamina and supplies."),
             TEXT("Look for ammo or laser heat below the gauges.")},
            {TEXT("Right trigger"), TEXT("Point at food or water and squeeze to take it."),
             TEXT("Look for the amber dot. Intact glass blocks pickups.")},
            {TEXT("A  /  B"), TEXT("With food in hand, press A to use one."),
             TEXT("Press B to pack the rest and free your hand.")},
            {TEXT("Backpack"), TEXT("Select food, water or a medkit to use one."),
             TEXT("Choose slot A or B to change its weapon.")}
        }, TEXT("Holster your gun before squeezing the right grip to open the pack.")},
        {TEXT("Planting and harvest"), {
            {TEXT("Right trigger"), TEXT("Point at a bed to check its growth."),
             TEXT("Select an empty bed to plant carrot or cabbage.")},
            {TEXT("Water"), TEXT("Use one bottle at planting and one at 50%."),
             TEXT("The six starter beds only need the second bottle.")},
            {TEXT("Right trigger"), TEXT("Squeeze over a ripe crop to harvest it."),
             TEXT("Press A to eat one or B to store the harvest.")},
            {TEXT("Seed depot"), TEXT("Select Store pack to deposit supplies."),
             TEXT("Choose Pack rations to take bottled water.")}
        }, TEXT("Dry crops wait for bottled water. The pump fills a separate reserve.")},
        {TEXT("Around the station"), {
            {TEXT("Build"), TEXT("Choose a turret or shelter in the backpack."),
             TEXT("Aim at level ground. Pull the trigger at Build.")},
            {TEXT("Right grip"), TEXT("Cancel placement or close a panel."),
             TEXT("For a greenhouse, select Cover at the bed.")},
            {TEXT("Lift pad"), TEXT("Stand on the pad and pull the right trigger."),
             TEXT("Release, select a floor and stay until you arrive.")},
            {TEXT("Clinic"), TEXT("Find Joy on the medical center's first floor."),
             TEXT("Pull the trigger and choose Treatment to heal.")}
        }, TEXT("Register samples south of the fields. Analyze them inside for seeds.")},
        {TEXT("Weapons and sights"), {
            {TEXT("A  /  B"), TEXT("Draw the carbine with A or the launcher with B."),
             TEXT("These are the starting slots. Press again to holster.")},
            {TEXT("Right grip"), TEXT("Raise or lower the sight on a drawn gun."),
             TEXT("Turn your wrist to aim. Lower the sight to interact.")},
            {TEXT("Right trigger"), TEXT("Aim away from nearby items to attack."),
             TEXT("Hold for the carbine or laser. Tap for single shots.")},
            {TEXT("Stick click"), TEXT("Press the right stick in to reload or vent."),
             TEXT("The laser vents automatically if it overheats.")}
        }, TEXT("Keep your distance when firing rockets. A close blast can hurt you.")},
        {TEXT("Driving and vehicle weapons"), {
            {TEXT("X"), TEXT("Stand by a vehicle to board it."),
             TEXT("Stop on clear ground and press X again to exit.")},
            {TEXT("Left stick"), TEXT("Push forward, reverse or steer."),
             TEXT("Release the left trigger and center the stick to brake.")},
            {TEXT("Left trigger"), TEXT("Hold for nitro on the ground."),
             TEXT("Steering is less responsive. Pull back to slow down.")},
            {TEXT("Left grip"), TEXT("Hold to look behind a ground vehicle."),
             TEXT("Release to return to the cab and enable its gun.")}
        }, TEXT("In a tank or VTOL, aim with the right hand and pull the right trigger.")},
        {TEXT("Jetpack and VTOL flight"), {
            {TEXT("Y  /  X"), TEXT("Press Y on foot to start the jetpack."),
             TEXT("Use X beside the VTOL to board it. Land before exit.")},
            {TEXT("Right stick"), TEXT("Push up to climb or down to descend."),
             TEXT("Hold down to land and stop the jetpack safely.")},
            {TEXT("Left trigger"), TEXT("Hold for forward thrust. Steer with the left stick."),
             TEXT("Pull back to override thrust. Release to slow down.")},
            {TEXT("Left grip"), TEXT("Squeeze once to shift up a gear."),
             TEXT("Flight starts in gear 2 and cycles from 5 back to 1.")}
        }, TEXT("Pressing Y in midair cuts the jetpack and makes you fall.")}
    };
}
