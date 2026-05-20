#!/bin/bash
# setup.sh - Create directory structure and placeholder images

# Create images directory
mkdir -p images

# Create placeholder images using ImageMagick (if installed)
# If ImageMagick is not installed, you can create empty files or use fallback drawing

echo "Creating placeholder images..."

# Create colored rectangles as placeholder images
for fish in clownfish goldfish angelfish guppy tang parrotfish butterflyfish damselfish \
            barracuda morayeel lionfish piranha grouper \
            greatwhite tigershark hammerhead bullshark \
            swordfish marlin octopus squid; do
    
    # Determine color based on fish type
    case $fish in
        clownfish)     color="orange";;
        goldfish)      color="gold";;
        angelfish)     color="cyan";;
        guppy)         color="pink";;
        tang)          color="blue";;
        parrotfish)    color="green";;
        butterflyfish) color="yellow";;
        damselfish)    color="navy";;
        barracuda|morayeel) color="silver";;
        lionfish)      color="red";;
        piranha)       color="darkred";;
        grouper)       color="olive";;
        greatwhite|tigershark|hammerhead|bullshark) color="gray";;
        swordfish|marlin) color="steelblue";;
        octopus|squid) color="purple";;
        *)             color="brown";;
    esac
    
    # Create colored PNG using ImageMagick convert if available
    if command -v convert &> /dev/null; then
        convert -size 100x60 xc:$color -fill black -draw "circle 50,30 50,10" \
                -draw "polygon 80,20 100,30 80,40" images/${fish}.png
        echo "  Created images/${fish}.png"
    else
        echo "  Warning: ImageMagick not installed. Using fallback drawings."
        # Create empty file as placeholder
        touch images/${fish}.png
    fi
done

echo "Setup complete!"
echo ""
echo "To install ImageMagick for better images:"
echo "  sudo apt-get install imagemagick"
echo ""
echo "To compile and run:"
echo "  make clean"
echo "  make"
echo "  ./aquarium"